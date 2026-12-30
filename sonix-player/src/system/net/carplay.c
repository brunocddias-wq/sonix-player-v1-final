// Experimental local monitor. Only the audio thread produces PCM. The network
// worker owns all sockets and cannot apply back pressure to ALSA.
#ifndef HOST_BUILD
#define _GNU_SOURCE
#include "carplay.h"
#include "carplay_page.h"
#include "src/system/device/system.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <errno.h>
#include "src/system/audio/decimate.h"
#include <poll.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

enum { BLOCK = 882, MAX_BLOCK = 960, CAP = 16384 };
typedef struct {
	int16_t l, r;
} stereo_t;
// Single producer, single consumer. Power-of-two capacity also preserves
// indexing across uint32_t wrap. No mutex on the playback thread.
static stereo_t ring[CAP];
static atomic_uint produced, consumed, discard;
static atomic_bool receiving, running;
static atomic_uint input_rate, input_bits, reject_reason, dropped, source_rate;
static unsigned last_rate, ticks, silent;
static int64_t started, cpu_start;
static unsigned test_left; // owned only by the network worker

static bool under(const char *path, const char *root) {
	if (!root || !*root) return false;
	size_t len = strlen(root);
	return !strncmp(path, root, len) && path[len] == '/';
}

// HiBy presents the same card via three symlinks. Do not resolve paths
// on the audio thread or accept arbitrary absolute paths.
static bool local_track(const char *path) {
	const char *root = storage_sd_root();
	if (!root || !path || strstr(path, "/../")) return false;
	if (under(path, root)) return true;
	static const char *const names[] = {"/mnt/sd_0", "/data/mnt/sd_0", "/usr/data/mnt/sd_0"};
	bool card = false, track = false;
	for (unsigned i = 0; i < 3; i++) {
		card |= !strcmp(root, names[i]);
		track |= under(path, names[i]);
	}
	return card && track;
}
static int listener;
static pthread_t worker;
static char token[33];

void carplay_flush(void) {
	if (receiving)
		discard = atomic_load(&produced);
}

void carplay_feed(const char *path, const void *pcm, size_t frames, int channels, int bits, int rate) {
	if (!atomic_load(&receiving))
		return;
	input_rate = rate;
	input_bits = bits;
	if (!local_track(path)) {
		reject_reason = 1;
		return;
	}
	bool supported = rate == 44100 || rate == 48000 || rate == 88200 || rate == 96000;
	if (!supported || (channels != 1 && channels != 2) || (bits != 16 && bits != 32)) {
		reject_reason = 2;
		return;
	}
	reject_reason = 0;
	unsigned pos = produced;
	if (source_rate != (unsigned)rate) {
		discard = pos;
		source_rate = rate;
	}
	size_t free_frames = CAP - (pos - consumed);
	if (frames > free_frames) atomic_fetch_add(&dropped, frames - free_frames);
	if (frames > free_frames)
		frames = free_frames;
	size_t at = pos % CAP;
	if (bits == 16 && channels == 2) {
		size_t first = frames < CAP - at ? frames : CAP - at;
		memcpy(ring + at, pcm, first * sizeof(*ring));
		memcpy(ring, (const stereo_t *)pcm + first, (frames - first) * sizeof(*ring));
	} else {
		const int16_t *s = pcm;
		const int32_t *w = pcm;
		for (size_t i = 0; i < frames; i++) {
			size_t l = i * channels, r = l + channels - 1;
			ring[(at + i) % CAP] = (stereo_t){bits == 16 ? s[l] : w[l] >> 16, bits == 16 ? s[r] : w[r] >> 16};
		}
	}
	produced = pos + (unsigned)frames;
}

static int64_t millis(void);
static bool send_bytes(int fd, const void *p, size_t n) {
	// A slow receiver may stall this worker briefly, never the playback thread.
	const unsigned char *bytes = p;
	// A 40 ms Wi-Fi stall is not a disconnect. Bound the total wait, and
	// recheck the stop flag every 50 ms so closing the UI never waits on TCP.
	int64_t until = millis() + 1500;
	while (n && running && millis() < until) {
		struct pollfd out = {fd, POLLOUT, 0};
		int ready = poll(&out, 1, 50);
		if (!ready || (ready < 0 && errno == EINTR)) continue;
		if (ready < 0 || !(out.revents & POLLOUT)) return false;
		ssize_t sent = send(fd, bytes, n, MSG_NOSIGNAL | MSG_DONTWAIT);
		if (sent < 0 && (errno == EAGAIN || errno == EINTR)) continue;
		if (sent <= 0)
			return false;
		bytes += sent;
		n -= sent;
	}
	return n == 0;
}
static bool private_ip(struct in_addr addr) {
	uint32_t n = ntohl(addr.s_addr);
	return n >> 24 == 10 || n >> 20 == 0xac1 || n >> 16 == 0xc0a8;
}
static int64_t millis(void) {
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}
#define COMMON "Cache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\n"
#define SEND(fd, s) send_bytes(fd, s, sizeof(s) - 1)
// Only the worker touches this filter or its scratch buffer. The hardware
// still receives the original samples. Deliver 44.1/48 directly to Web Audio.
static decimator_t half;
static int32_t wide[2 * MAX_BLOCK * 2];
static void convert(stereo_t *out, unsigned pos, unsigned take, unsigned rate) {
	if (rate <= 48000) {
		for (unsigned i = 0; i < take; i++) out[i] = ring[(pos + i) % CAP];
		return;
	}
	unsigned count = rate / 50;
	for (unsigned i = 0; i < count; i++) {
		stereo_t frame = i < take ? ring[(pos + i) % CAP] : (stereo_t){0};
		wide[i*2] = frame.l * 65536;
		wide[i*2+1] = frame.r * 65536;
	}
	int frames = decimate_s32(&half, wide, count);
	for (int i = 0; i < frames; i++) {
		out[i].l = wide[i*2] >> 16;
		out[i].r = wide[i*2+1] >> 16;
	}
}

#include "carplay_icon.h"
// One remembered receiver. The QR grants only the current session.
// Only pair on a trusted hotspot, HTTP has no transport encryption.
#ifndef CARPLAY_PAIR_FILE
#define CARPLAY_PAIR_FILE "/usr/data/sonix_carplay.key"
#endif
static char pin[9], host[48];
static int attempts;

const char *carplay_pin(void) { return pin; }
bool carplay_forget(void) {
#ifdef SONIX_SHINE
	if (running || (unlink(CARPLAY_PAIR_FILE ".radio") && errno != ENOENT)) return false;
#endif
	return !running && (!unlink(CARPLAY_PAIR_FILE) || errno == ENOENT);
}

static bool random_hex(char out[33]) {
	unsigned char key[16];
	int fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
	if (fd < 0) return false;
	ssize_t n = read(fd, key, sizeof key);
	close(fd);
	if (n != sizeof key) return false;
	for (size_t i = 0; i < sizeof key; i++)
		snprintf(out + 2*i, 3, "%02x", key[i]);
	return true;
}

#ifdef SONIX_SHINE
#include "carplay_radio.h"
#endif

static bool remembered(const char *req) {
	const char *cookies = strcasestr(req, "\r\nCookie:");
	if (!cookies) return false;
	const char *end = strstr(cookies + 2, "\r\n");
	char key[33] = {0};
	int fd = open(CARPLAY_PAIR_FILE, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
	if (fd < 0) return false;
	ssize_t n = read(fd, key, sizeof key);
	close(fd);
	if (n != 32 || strspn(key, "0123456789abcdef") != 32) return false;
	for (const char *p = cookies + 9; p && p < end;) {
		while (*p == ' ') p++;
		if (end - p >= 42 && !strncmp(p, "sonix_car=", 10) &&
		    !memcmp(p+10, key, 32) && (p+42 == end || p[42] == ';')) return true;
		p = strchr(p, ';');
		if (p) p++;
	}
	return false;
}

static void session(int fd, const char *req) {
	const char *field = "\r\nX-Sonix-Pair: ";
	const char *p = strcasestr(req, field);
	if (!p || !strcasestr(req, host)) goto denied;
	p += strlen(field);
	if (!strncmp(p, "check\r\n", 7)) {
		if (!remembered(req)) goto denied;
		SEND(fd, "HTTP/1.1 200 OK\r\n" COMMON "Content-Type: text/plain\r\n\r\n");
	} else {
		if (!attempts) goto denied;
		attempts--;
		if (strncmp(p, pin, 8) || strncmp(p+8, "\r\n", 2)) goto denied;
		char key[33], reply[320];
		if (!random_hex(key)) goto denied;
		int file = open(CARPLAY_PAIR_FILE, O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC|O_NOFOLLOW, 0600);
		if (file < 0) goto denied;
		ssize_t n = write(file, key, 32);
		if (close(file) || n != 32) goto denied;
		attempts = 0;
		snprintf(reply, sizeof reply, "HTTP/1.1 200 OK\r\n" COMMON "Content-Type: text/plain\r\n"
			"Set-Cookie: sonix_car=%s; Path=/app/; Max-Age=31536000; HttpOnly; SameSite=Strict\r\n\r\n", key);
		send_bytes(fd, reply, strlen(reply));
	}
	send_bytes(fd, token, 32);
	return;
denied:
	SEND(fd, "HTTP/1.1 403 Forbidden\r\n" COMMON "\r\n");
}

static bool request(int fd, char *req) {
	// Ignore request bodies. Only actual HTTP headers may authorize pairing.
	strstr(req, "\r\n\r\n")[2] = 0;
#ifdef SONIX_SHINE
	// Amperfy downloads the base URL before it tries any login API.
	if (*station && (!strncmp(req, "GET / HTTP/1.1\r\n", 16) ||
	                 !strncmp(req, "GET / HTTP/1.0\r\n", 16))) {
		SEND(fd, "HTTP/1.1 200 OK\r\n" COMMON "Content-Type: text/plain\r\nContent-Length: 5\r\n\r\nSonix");
		return false;
	}
	if (*station && !strncmp(req, "GET /rest/", 10)) {
		radio_rest(fd, req+10);
		return false;
	}
	if (*station) {
		char path[64];
		snprintf(path, sizeof path, "/%s/sonix.mp3 HTTP/1.", station);
		if (!strncmp(req, "HEAD ", 5) && !strncmp(req+5, path, strlen(path))) {
			radio_event("HEAD", 200);
			SEND(fd, RADIO_HEADER);
			return false;
		}
		if (!strncmp(req, "GET ", 4) && !strncmp(req+4, path, strlen(path))) {
			// AudioStreaming 1.4.5 reads just the response headers for
			// this probe. Never evict the current listener or run a
			// second encoder. Live audio has no seekable byte range.
			if (strcasestr(req, "\r\nRange: bytes=0-1\r\n")) {
				radio_event("probe", 200);
				SEND(fd, RADIO_HEADER);
				return false;
			}
			return open_radio(fd, strcasestr(req, "\r\nRange:") != NULL);
		}
		if (strstr(req, "/sonix.mp3 HTTP/1.")) radio_event("unknown station", 404);
	}
#endif
	if (!strncmp(req, "POST /app/session HTTP/1.", 25)) {
		session(fd, req);
		return false;
	}
	if (!strncmp(req, "GET /app/icon.png HTTP/1.", 25)) {
		SEND(fd, "HTTP/1.1 200 OK\r\n" COMMON "Content-Type: image/png\r\n\r\n");
		send_bytes(fd, icon_png, sizeof icon_png);
		return false;
	}
	char prefix[64];
	snprintf(prefix, sizeof prefix, "GET /%s/", token);
		bool app = !strncmp(req, "GET /app/ HTTP/1.", 17);
	if (app || !strncmp(req, prefix, strlen(prefix))) {
		const char *route = req + (app ? 9 : strlen(prefix));
		if (!strncmp(route, " HTTP/1.", 8)) {
			SEND(fd, "HTTP/1.1 200 OK\r\n" COMMON "X-Frame-Options: DENY\r\nContent-Type: text/html; charset=utf-8\r\n\r\n");
			SEND(fd, page);
			return false;
		}
		bool test = !strncmp(route, "test.pcm HTTP/1.", 16);
		if (test || !strncmp(route, "live.pcm HTTP/1.", 16)) {
			int limit = 65536;
			int on = 1;
			setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
			setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &limit, sizeof limit);
			if (!SEND(fd, "HTTP/1.1 200 OK\r\n" COMMON "Content-Type: application/octet-stream\r\nTransfer-Encoding: chunked\r\n\r\n")) return false;
#ifdef SONIX_SHINE
			close_radio();
#endif
			test_left = test ? 100 : 0;
			return true;
		}
	}
	SEND(fd, "HTTP/1.1 404 Not Found\r\n" COMMON "\r\n");
	return false;
}
static int64_t cpu_ms(void) {
	struct timespec ts;
	if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts)) return 0;
	return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}
static void finish_stream(int fd, const char *reason) {
	receiving = false;
	close(fd);
	fprintf(stderr, "CarPlay: %s ms=%lld worker_cpu_ms=%lld blocks=%u empty=%u dropped_frames=%u\n",
	        reason, (long long)(millis()-started), (long long)(cpu_ms()-cpu_start), ticks, silent, (unsigned)dropped);
}
static bool tick(int fd) {
	// One HTTP chunk per 20 ms. The browser reassembles packets independently
	// of TCP boundaries. Both targets use little-endian PCM and uint32_t.
	struct {
		char prefix[8];
		uint32_t rate, bits, reason, frames;
		stereo_t block[MAX_BLOCK];
		char crlf[2];
	} packet = {0};
	_Static_assert(16 + BLOCK * sizeof(stereo_t) == 0xdd8, "PCM packet length");
	packet.rate = input_rate;
	packet.bits = input_bits;
	packet.reason = reject_reason;
	unsigned rate = source_rate;
	unsigned pos = consumed;
	unsigned available = produced - pos;
	unsigned cut = atomic_exchange(&discard, pos);
	if (rate != source_rate) {
		// The producer started a new format. Never interpret old frames
		// at its rate. A new cut stays pending until the next tick.
		consumed = pos + available;
		available = 0;
		pos = consumed;
	}
	if (cut - pos <= available) {
		available -= cut - pos;
		if (cut != pos && rate > 48000) decimate_reset(&half);
		pos = cut;
	}
#ifdef SONIX_SHINE
	if (filter && (rate != last_rate || pos != consumed)) {
		shine_resampler_close(filter);
		filter = NULL;
	}
#endif
	if (rate != last_rate) {
		if (rate > 48000) decimate_init(&half, 2, 2);
		if (packet.rate) fprintf(stderr, "CarPlay: PCM %u Hz %u bit -> %u Hz\n",rate,packet.bits,rate>48000?rate/2:rate);
		last_rate = rate;
	}
	unsigned needed = rate / 50;
	unsigned take = available < needed ? available : needed;
	ticks++;
	if (!take) silent++;
	convert(packet.block, pos, take, rate);
	consumed = pos + take;
	packet.frames = take;
	if (!packet.reason) packet.rate = rate;
	if (test_left) {
		// 441 Hz at a low level, generated here, through the same transport.
		packet.rate = 44100;
		packet.bits = 16;
		packet.reason = 0;
		packet.frames = BLOCK;
		for (int i = 0; i < BLOCK; i++) {
			int phase = ((100 - test_left) * BLOCK + i + 25) % 100;
			int16_t v = (abs(phase - 50) - 25) * 48;
			packet.block[i] = (stereo_t){v, v};
		}
	}
	// The receiver learns the frame length from the 16-byte header.
	bool at48 = !packet.reason && (packet.rate == 48000 || packet.rate == 96000);
#ifdef SONIX_SHINE
	if (radio) {
		bool sent = radio_write(fd, packet.block, at48);
		radio_report(packet.block, take, packet.reason, sent);
		return sent;
	}
#endif
	size_t payload = at48 ? 0xf10 : 0xdd8;
	memcpy(packet.prefix, at48 ? "000f10\r\n" : "000dd8\r\n", 8);
	memcpy((unsigned char *)&packet + 8 + payload, "\r\n", 2);
	if (!send_bytes(fd, &packet, 8 + payload + 2)) return false;
	if (test_left && !--test_left) {
		SEND(fd, "0\r\n\r\n");
		return false;
	}
	return true;
}
static void *serve(void *unused) {
	(void)unused;
	int stream = -1, client = -1;
	char header[4096];
	size_t used = 0;
	int64_t next = 0, deadline = 0;
	while (running) {
		struct pollfd fds[] = {{client < 0 ? listener : -1, POLLIN, 0}, {client, POLLIN, 0}};
		int64_t now = millis();
		int delay = stream < 0 ? -1 : next > now ? (int)(next - now) : 0;
		if (client >= 0 && stream < 0)
			delay = deadline > now ? (int)(deadline - now) : 0;
		poll(fds, 2, delay);
		now = millis();
		if (stream >= 0 && now >= next) {
			if (!tick(stream)) {
				finish_stream(stream, "disconnected");
#ifdef SONIX_SHINE
				close_radio();
#endif
				stream = -1;
			}
			// Catch up short scheduling stalls without permanently drifting behind ALSA.
			next = now - next > 150 ? now + 20 : next + 20;
		}
		if (client >= 0 && (fds[1].revents || now >= deadline)) {
			ssize_t n = recv(client, header + used, sizeof header - used - 1, MSG_DONTWAIT);
			if (n > 0) {
				used += n;
				header[used] = 0;
			}
			if (n <= 0 || now >= deadline || used == sizeof header - 1 || strstr(header, "\r\n\r\n")) {
				if (n > 0 && strstr(header, "\r\n\r\n") && request(client, header)) {
					if (stream >= 0) {
						finish_stream(stream, "replaced");
					}
					started = millis();
					cpu_start = cpu_ms();
					last_rate = ticks = silent = dropped = 0;
					source_rate = 44100;
#ifdef SONIX_SHINE
					if (radio) fprintf(stderr, "CarPlay: connected MP3\n");
					else
#endif
					fprintf(stderr, "CarPlay: connected %s\n", test_left ? "test" : "PCM");
					stream = client;
					next = now;
					consumed = atomic_load(&produced);
					discard = atomic_load(&consumed);
					input_rate = input_bits = reject_reason = 0;
					receiving = !test_left;
				} else
					close(client);
				client = -1;
			}
		}
		if (fds[0].revents & POLLIN) {
			struct sockaddr_in peer;
			socklen_t len = sizeof peer;
			int fd = accept4(listener, (struct sockaddr *)&peer, &len, SOCK_CLOEXEC);
			if (fd >= 0) {
				if (client >= 0 || !private_ip(peer.sin_addr))
					close(fd);
				else {
					client = fd;
					deadline = now + 2000;
					used = 0;
				}
			}
		}
	}
	receiving = false;
	if (client >= 0)
		close(client);
	if (stream >= 0) finish_stream(stream, "stopped");
#ifdef SONIX_SHINE
	close_radio();
#endif
	return NULL;
}
bool carplay_running(void) { return running; }

bool carplay_start(const char *ip, char *url, size_t size) {
	struct sockaddr_in addr = {.sin_family = AF_INET};
	if (running || inet_pton(AF_INET, ip, &addr.sin_addr) != 1 || !private_ip(addr.sin_addr))
		return false;
	char secret[33];
	if (!random_hex(token) || !random_hex(secret)) return false;
	secret[8] = 0;
	snprintf(pin, sizeof pin, "%08u", (unsigned)(strtoul(secret, NULL, 16) % 100000000));
	attempts = 5;
	addr.sin_port = htons(4398);
	snprintf(host, sizeof host, "\r\nHost: %s:4398\r\n", ip);
	listener = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	if (listener < 0)
		return false;
	int reuse = 1;
	setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse);
	socklen_t len = sizeof addr;
	if (bind(listener, (struct sockaddr *)&addr, len) || listen(listener, 4) || getsockname(listener, (struct sockaddr *)&addr, &len))
		goto fail;
	int chars = snprintf(url, size, "http://%s:%u/%s/", ip, ntohs(addr.sin_port), token);
	if (chars < 0 || (size_t)chars >= size)
		goto fail;
#ifdef SONIX_SHINE
	radio_setup(ip);
#endif
	running = true;
	if (!pthread_create(&worker, NULL, serve, NULL))
		return true;
	running = false;
fail:
	close(listener);
	return false;
}
void carplay_stop(void) {
	if (!atomic_exchange(&running, false))
		return;
	shutdown(listener, SHUT_RDWR);
	pthread_join(worker, NULL);
	close(listener);
	memset(token, 0, sizeof token);
}
#endif
