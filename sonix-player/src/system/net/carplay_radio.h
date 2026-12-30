// Private implementation included by carplay.c. Only the network worker
// touches the encoder. The target build supplies Shine v4.0.1.
#include <shine.h>
#include <shine_resample.h>
#include "src/system/core/md5.h"

#define RADIO_FILE CARPLAY_PAIR_FILE ".radio"
static char password[17], station[33], address[48];
static shine_t radio;
static shine_resampler_t *filter;
// 192 (default, lighter on the CPU) or 320 kb/s. Set from the UI thread,
// read by the network worker when the next radio stream opens.
static atomic_int radio_kbps = 192;
void carplay_set_radio_kbps(int kbps) { radio_kbps = kbps == 320 ? 320 : 192; }

// Worker only. Never log request targets, credentials or track names.
static unsigned radio_bytes, radio_pcm, radio_signal, radio_events;
static int64_t event_window;

static void radio_event(const char *kind, int status) {
	int64_t now = millis();
	if (now - event_window >= 10000) {
		event_window = now;
		radio_events = 0;
	}
	if (radio_events++ < 12)
		fprintf(stderr, "CarPlay: radio %s HTTP %d\n", kind, status);
}

static void radio_report(const stereo_t *block, unsigned take, unsigned reason, bool sent) {
	radio_pcm += take;
	unsigned count = last_rate > 48000 ? (take+1)/2 : take;
	for (unsigned i = 0; i < count; i++) {
		if (block[i].l || block[i].r) {
			radio_signal++;
			break;
		}
	}
	if (!sent || ticks == 25 || ticks == 250 || ticks % 3000 == 0)
		fprintf(stderr, "CarPlay: radio ms=%lld rate=%u bits=%u reason=%u pcm_frames=%u signal_blocks=%u mp3_bytes=%u tx=%s\n",
		        (long long)(millis()-started), (unsigned)input_rate, (unsigned)input_bits, reason,
		        radio_pcm, radio_signal, radio_bytes, sent ? "ok" : "failed");
}

static void radio_setup(const char *ip) {
	char keys[65] = {0};
	password[0] = station[0] = 0;
	int fd = open(RADIO_FILE, O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
	if (fd >= 0) {
		ssize_t n = read(fd, keys, sizeof keys);
		close(fd);
		if (n != 64 || strspn(keys, "0123456789abcdef") != 64) return;
	} else {
		if (errno != ENOENT || !random_hex(keys) || !random_hex(keys+32)) return;
		fd = open(RADIO_FILE, O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW|O_CLOEXEC, 0600);
		if (fd < 0) return;
		ssize_t n = write(fd, keys, 64);
		if (close(fd) || n != 64) {
			unlink(RADIO_FILE);
			return;
		}
	}
	memcpy(password, keys, 16);
	memcpy(station, keys+32, 33);
	snprintf(address, sizeof address, "http://%s:4398", ip);
}

const char *carplay_radio_password(void) { return running ? password : ""; }

// Amperfy uses XML and the standard Subsonic salted-token login.
// Only accept the generated ASCII credentials, never legacy plain passwords.
static bool radio_auth(char *query) {
	const char *user = NULL, *salt = NULL, *digest = NULL;
	char *item;
	while ((item = strsep(&query, "&"))) {
		if (!strncmp(item, "u=", 2)) user = item+2;
		if (!strncmp(item, "s=", 2)) salt = item+2;
		if (!strncmp(item, "t=", 2)) digest = item+2;
	}
	if (!user || strcmp(user, "sonix") || !salt || strlen(salt)<6 || strlen(salt)>64 ||
	    !digest || strlen(digest)!=32) return false;
	char input[81], expected[33];
	snprintf(input, sizeof input, "%s%s", password, salt);
	md5_hex(input, strlen(input), expected);
	return !strcmp(expected, digest);
}

static void radio_rest(int fd, char *action) {
	static const struct { const char *method, *body; } empty[] = {
		{"ping", ""}, {"getMusicFolders", "<musicFolders/>"}, {"getIndexes", "<indexes/>"},
		{"getGenres", "<genres/>"}, {"getArtists", "<artists/>"}, {"getAlbumList2", "<albumList2/>"},
		{"getPlaylists", "<playlists/>"}, {"getPodcasts", "<podcasts/>"}, {"getStarred2", "<starred2/>"},
		{"getNewestPodcasts", "<newestPodcasts/>"}, {"search3", "<searchResult3/>"},
		{"getRandomSongs", "<randomSongs/>"}, {"getOpenSubsonicExtensions", "<openSubsonicExtensions/>"}
	};
	char *tail = strchr(action, ' ');
	if (tail) *tail = 0;
	char *query = strchr(action, '?');
	if (query) *query++ = 0;
	char *suffix = strstr(action, ".view");
	if (suffix && !suffix[5]) *suffix = 0;
	char xml[768], list[320];
	const char *body = NULL;
	bool valid = query && radio_auth(query);
	if (valid) {
		if (!strcmp(action, "getInternetRadioStations")) {
			radio_event("station list", 200);
			snprintf(list, sizeof list, "<internetRadioStations><internetRadioStation id=\"1\" "
			         "name=\"Sonix CarPlay\" streamUrl=\"%s/%s/sonix.mp3\"/></internetRadioStations>",
			         address, station);
			body = list;
		}
		for (size_t i=0; i<sizeof empty/sizeof empty[0]; i++)
			if (!strcmp(action, empty[i].method)) body = empty[i].body;
	}
	snprintf(xml, sizeof xml, "<subsonic-response xmlns=\"http://subsonic.org/restapi\" "
	         "version=\"1.16.1\" status=\"%s\">%s</subsonic-response>", body ? "ok" : "failed",
	         body ? body : valid ? "<error code=\"0\" message=\"Radio only\"/>" :
	         "<error code=\"40\" message=\"Unauthorized\"/>");
	SEND(fd, "HTTP/1.1 200 OK\r\n" COMMON "Content-Type: application/xml; charset=utf-8\r\n\r\n");
	send_bytes(fd, xml, strlen(xml));
}

static int16_t samples[1152 * 2];
static size_t filled;

static void close_radio(void) {
	shine_resampler_close(filter);
	filter = NULL;
	if (radio) shine_close(radio);
	radio = NULL;
	filled = 0;
}

static bool radio_write(int fd, const stereo_t *block, bool source48) {
	static stereo_t output[BLOCK];
	if (source48) {
		if (!filter) filter = shine_resampler_open(48000, 44100, 2);
		if (!filter) { fprintf(stderr, "CarPlay: radio resampler unavailable\n"); return false; }
		static int16_t left[BLOCK+1], right[BLOCK+1];
		const int16_t *in[] = {&block[0].l, &block[0].r};
		int16_t *out[] = {left, right};
		if (shine_resample(filter, in, 2, MAX_BLOCK, out) != BLOCK) return false;
		for (unsigned i=0; i<BLOCK; i++) output[i] = (stereo_t){left[i],right[i]};
		block = output;
	}
	for (size_t i = 0; i < BLOCK;) {
		size_t n = 1152 - filled;
		if (n > BLOCK - i) n = BLOCK - i;
		memcpy(samples + 2 * filled, block + i, n * sizeof(*block));
		filled += n;
		i += n;
		if (filled == 1152) {
			int bytes = 0;
			unsigned char *frame = shine_encode_buffer_interleaved(radio, samples, &bytes);
			filled = 0;
			if (!frame || bytes < 0) {
				fprintf(stderr, "CarPlay: radio encoder failure\n");
				return false;
			}
			if (bytes && !send_bytes(fd, frame, bytes)) return false;
			radio_bytes += bytes;
		}
	}
	return true;
}

static bool radio_header(int fd) {
	char head[256];
	int n = snprintf(head, sizeof head, "HTTP/1.1 200 OK\r\n" COMMON "Content-Type: audio/mpeg\r\nAccept-Ranges: none\r\n"
	                 "icy-name: Sonix CarPlay\r\nicy-br: %d\r\n\r\n", (int)radio_kbps);
	return n > 0 && (size_t)n < sizeof head && send_bytes(fd, head, (size_t)n);
}
static bool open_radio(int fd, bool ranged) {
	shine_config_t config = {.wave = {.channels = 2, .samplerate = 44100}};
	shine_set_config_mpeg_defaults(&config.mpeg);
	config.mpeg.mode = SHINE_STEREO;
	config.mpeg.bitrate = radio_kbps;
	config.mpeg.quality = 0;
	shine_t next = shine_initialise(&config);
	if (!next || shine_samples_per_pass(next) != 1152) {
		radio_event("encoder unavailable", 503);
		if (next) shine_close(next);
		SEND(fd, "HTTP/1.1 503 Service Unavailable\r\n" COMMON "\r\n");
		return false;
	}
	int on = 1;
	setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
	if (!radio_header(fd)) {
		radio_event("header write failed", 0);
		shine_close(next);
		return false;
	}
	close_radio();
	radio_event(ranged ? "GET range" : "GET", 200);
	radio_bytes = radio_pcm = radio_signal = 0;
	radio = next;
	test_left = 0;
	return true;
}
