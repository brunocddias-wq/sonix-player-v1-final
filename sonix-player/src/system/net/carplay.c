// Experimental local monitor. Only the audio thread produces PCM. The network
// worker owns all sockets and cannot apply back pressure to ALSA.
#ifndef HOST_BUILD
#define _GNU_SOURCE
#include "carplay.h"
#include "src/system/device/system.h"
#include <arpa/inet.h>
#include <fcntl.h>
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

enum { BLOCK = 882, CAP = 8192 };
typedef struct {
	int16_t l, r;
} stereo_t;
// Single producer, single consumer. Power-of-two capacity also preserves
// indexing across uint32_t wrap. No mutex on the playback thread.
static stereo_t ring[CAP];
static atomic_uint produced, consumed, discard;
static atomic_bool receiving, running;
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
	const char *root = storage_sd_root();
	if (!root || !*root || strncmp(path, root, strlen(root)) || path[strlen(root)] != '/' || rate != 44100 || (channels != 1 && channels != 2) || (bits != 16 && bits != 32))
		return;
	unsigned pos = produced;
	size_t free_frames = CAP - (pos - consumed);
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

static const char page[] = "<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'>"
						   "<title>Sonix CarPlay LAB</title><style>body{background:#101820;color:white;text-align:center;font:18px system-ui;margin:18vh auto}button{background:#81f2ca;border:0;border-radius:40px;padding:18px 45px;font-size:24px}</style>"
						   "<h1>Sonix</h1><p>CarPlay LAB · 44.1 kHz</p><audio id=a playsinline></audio><button id=b>▶</button>"
						   "<script>const a1=document.querySelector('audio'),btn=document.querySelector('button');let live=false,t;"
						   "function retry(){clearTimeout(t);if(live)t=setTimeout(start,2000)}"
						   "function start(){if(!live)return;a1.src='live.wav';a1.play().catch(e=>{if(e.name==='NotAllowedError'){live=false;btn.textContent='▶'}else retry()})}"
						   "a1.onerror=a1.onended=retry;btn.onclick=()=>{live=!live;btn.textContent=live?'■':'▶';clearTimeout(t);if(live)start();else{a1.removeAttribute('src');a1.load()}}</script>";
// RIFF sentinel lengths for a live, non-seekable stream (little-endian MIPS).
static const unsigned char wav[44] = "RIFF\xff\xff\xff\xffWAVEfmt \x10\0\0\0\1\0\2\0\x44\xac\0\0\x10\xb1\2\0\4\0\x10\0"
									 "data\xff\xff\xff\xff";
static bool send_bytes(int fd, const void *p, size_t n) {
	// A slow receiver may stall this worker briefly, never the playback thread.
	const unsigned char *bytes = p;
	while (n) {
		struct pollfd out = {fd, POLLOUT, 0};
		if (poll(&out, 1, 40) <= 0)
			return false;
		ssize_t sent = send(fd, bytes, n, MSG_NOSIGNAL | MSG_DONTWAIT);
		if (sent <= 0)
			return false;
		bytes += sent;
		n -= sent;
	}
	return true;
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
static bool request(int fd, char *req) {
	char prefix[64];
	snprintf(prefix, sizeof prefix, "GET /%s/", token);
	if (!strncmp(req, prefix, strlen(prefix))) {
		const char *route = req + strlen(prefix);
		if (!strncmp(route, " HTTP/1.", 8)) {
			SEND(fd, "HTTP/1.1 200 OK\r\n" COMMON "Content-Type: text/html; charset=utf-8\r\n\r\n");
			SEND(fd, page);
			return false;
		}
		if (!strncmp(route, "live.wav HTTP/1.", 16)) {
			if (strcasestr(req, "\r\nRange: bytes=0-1\r\n")) {
				SEND(fd, "HTTP/1.1 206 Partial Content\r\n" COMMON "Content-Type: audio/wav\r\nContent-Range: bytes 0-1/*\r\nContent-Length: 2\r\n\r\nRI");
				return false;
			}
			int limit = 16384;
			int on = 1;
			setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
			setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &limit, sizeof limit);
			return SEND(fd, "HTTP/1.1 200 OK\r\n" COMMON "Content-Type: audio/wav\r\nAccept-Ranges: none\r\n\r\n") && send_bytes(fd, wav, sizeof wav);
		}
	}
	SEND(fd, "HTTP/1.1 404 Not Found\r\n" COMMON "\r\n");
	return false;
}
static bool tick(int fd) {
	stereo_t block[BLOCK] = {0};
	unsigned pos = consumed;
	unsigned cut = atomic_exchange(&discard, pos);
	unsigned available = produced - pos;
	if (cut - pos <= available) {
		available -= cut - pos;
		pos = cut;
	}
	unsigned take = available < BLOCK ? available : BLOCK;
	for (unsigned i = 0; i < take; i++)
		block[i] = ring[(pos + i) % CAP];
	consumed = pos + take;
	return send_bytes(fd, block, sizeof block);
}
static void *serve(void *unused) {
	(void)unused;
	int stream = -1, client = -1;
	char header[4096];
	size_t used = 0;
	int64_t next = 0, deadline = 0;
	while (running) {
		struct pollfd fds[] = {{listener, POLLIN, 0}, {client, POLLIN, 0}};
		int64_t now = millis();
		int delay = stream < 0 ? -1 : next > now ? (int)(next - now) : 0;
		if (client >= 0 && stream < 0)
			delay = deadline > now ? (int)(deadline - now) : 0;
		poll(fds, 2, delay);
		now = millis();
		if (stream >= 0 && now >= next) {
			if (!tick(stream)) {
				receiving = false;
				close(stream);
				stream = -1;
			}
			next = now - next > 20 ? now + 20 : next + 20;
		}
		if (client >= 0 && (fds[1].revents || now >= deadline)) {
			ssize_t n = recv(client, header + used, sizeof header - used - 1, MSG_DONTWAIT);
			if (n > 0) {
				used += n;
				header[used] = 0;
			}
			if (n <= 0 || now >= deadline || used == sizeof header - 1 || strstr(header, "\r\n\r\n")) {
				if (n > 0 && strstr(header, "\r\n\r\n") && request(client, header)) {
					if (stream >= 0)
						close(stream);
					stream = client;
					next = now;
					consumed = atomic_load(&produced);
					discard = atomic_load(&consumed);
					receiving = true;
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
	if (stream >= 0)
		close(stream);
	return NULL;
}
bool carplay_running(void) { return running; }

bool carplay_start(const char *ip, char *url, size_t size) {
	struct sockaddr_in addr = {.sin_family = AF_INET};
	if (running || inet_pton(AF_INET, ip, &addr.sin_addr) != 1 || !private_ip(addr.sin_addr))
		return false;
	unsigned char key[16];
	int entropy = open("/dev/urandom", O_RDONLY);
	if (entropy < 0)
		return false;
	ssize_t n = read(entropy, key, sizeof key);
	close(entropy);
	if (n != sizeof key)
		return false;
	for (size_t i = 0; i < sizeof key; i++)
		snprintf(token + 2 * i, 3, "%02x", key[i]);
	listener = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	if (listener < 0)
		return false;
	socklen_t len = sizeof addr;
	if (bind(listener, (struct sockaddr *)&addr, len) || listen(listener, 4) || getsockname(listener, (struct sockaddr *)&addr, &len))
		goto fail;
	int chars = snprintf(url, size, "http://%s:%u/%s/", ip, ntohs(addr.sin_port), token);
	if (chars < 0 || (size_t)chars >= size)
		goto fail;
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
