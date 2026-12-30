"""Run python3 tests/test_carplay.py on a host with an RFC1918 interface."""
import ctypes as c
import http.client
import math
import struct
import time
from pathlib import Path
import subprocess
import tempfile
import urllib.parse

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    so = tmp + "/lab.so"
    subprocess.run(["gcc", "-shared", "-fPIC", "-pthread", "-Wall", "-Wextra", "-Werror",
                    f'-DCARPLAY_PAIR_FILE="{tmp}/pair"', "-I.", "src/system/net/carplay.c", "src/system/audio/decimate.c", "-xc", "-", "-o", so],
                   input=b'''#include <stdint.h>
#define DR_FLAC_IMPLEMENTATION
#include "src/system/decode/dr_flac.h"
const char *storage_sd_root(void){return "/mnt/sd_0";}
int decode(const char *file, int16_t *out) {
    drflac *f=drflac_open_file(file,NULL);
    if(!f||f->sampleRate!=44100||f->channels!=2||f->bitsPerSample!=16)return 0;
    int count=drflac_read_pcm_frames_s16(f,44100,out);
    drflac_close(f);
    return count;
}''', cwd=root, check=True)
    lab = c.CDLL(so)
    lab.carplay_start.restype = c.c_bool
    lab.carplay_start.argtypes = [c.c_char_p, c.c_char_p, c.c_size_t]
    lab.carplay_feed.argtypes = [c.c_char_p, c.c_void_p, c.c_size_t, c.c_int, c.c_int, c.c_int]
    url = c.create_string_buffer(128)
    assert not lab.carplay_start(b"0.0.0.0", url, len(url))
    assert any(lab.carplay_start(ip, url, len(url)) for ip in subprocess.check_output(["hostname", "-I"]).split())
    u = urllib.parse.urlsplit(url.value.decode())

    def get(path, status=200, headers=None):
        conn = http.client.HTTPConnection(u.netloc, timeout=3)
        conn.request("GET", path, headers=headers or {})
        response = conn.getresponse()
        assert response.status == status, (path, response.status)
        return response

    class Stream:
        def __init__(self):
            self.response = get(u.path + "live.pcm")
            assert self.read(3528) == bytes(3528)

        def read(self, size):
            self.info = struct.unpack("<IIII", self.response.read(16))
            rate, _, reason, _ = self.info
            return self.response.read(3840 if not reason and rate in (48000, 96000) else size)

        def close(self):
            self.response.close()

    def expect_pcm(stream, expected):
        # Scheduling can insert silent ticks before the test producer runs.
        for _ in range(8):
            block = stream.read(3528)
            if block == expected:
                return
            assert block == bytes(3528)
        raise AssertionError("no PCM received")

    try:
        assert b"live.pcm" in get(u.path).read()
        for path in ["/", "/live.pcm", u.path+"../", u.path+"sd/file"]:
            get(path, 404).close()
        fixture = tmp + "/tone.flac"
        subprocess.run(["ffmpeg", "-loglevel", "error", "-f", "lavfi", "-i",
                        "sine=frequency=523:sample_rate=44100:duration=1", "-ac", "2",
                        "-sample_fmt", "s16", fixture], check=True)
        decoded = (c.c_short * 88200)()
        assert lab.decode(fixture.encode(), decoded) == 44100
        assert max(decoded) > 2000
        stream = Stream()
        for alias in [b"/mnt/sd_0/", b"/data/mnt/sd_0/", b"/usr/data/mnt/sd_0/"]:
            lab.carplay_feed(alias+b"tone.flac", decoded, 4096, 2, 16, 44100)
            expect_pcm(stream, bytes(decoded)[:3528])
            assert stream.info == (44100, 16, 0, 882)
            for _ in range(4):
                stream.read(3528)
        lab.carplay_feed(b"/mnt/sd_0/tone.flac", decoded, 882, 2, 16, 32000)
        for _ in range(3):
            assert stream.read(3528) == bytes(3528)
        assert stream.info == (32000, 16, 2, 0)
        stream.close()
        print("PASS synthetic 16/44.1 FLAC via dr_flac, card aliases, unsupported rate rejection")
        stream = Stream()
        for rate in [96000, 48000, 88200, 44100]:
            frames = rate // 50
            # 32-bit left-aligned input. Ensure the local buffer is untouched.
            tone32 = (c.c_int32 * (2*frames))(*(int(2**29*math.sin(2*math.pi*500*(i//2)/rate))
                                                  for i in range(frames*2)))
            before = bytes(tone32)
            lab.carplay_feed(b"/mnt/sd_0/test.flac", tone32, frames, 2, 32, rate)
            for _ in range(6):
                payload = stream.read(3528)
                if stream.info == (rate, 32, 0, frames):
                    break
            assert stream.info == (rate, 32, 0, frames)
            assert before == bytes(tone32)
            left = memoryview(payload).cast('h')[::2]
            assert len(left) == (960 if rate in (48000, 96000) else 882)
            assert 8000 < max(left) < 8400
            left = left[50:]  # Ignore FIR startup.
            assert 8 <= sum(left[i]<0<=left[i+1] for i in range(len(left)-1)) <= 11
        stream.close()
        print("PASS 96/48, 88.2/44.1 and 32-bit input unchanged")
        for attempt in range(2):
            stream = Stream()
            for freq in [440, 880, 440, 660]:
                tone = (c.c_short * 1764)(*(int(4000*math.sin(i*freq*math.pi/44100)) for i in range(1764)))
                lab.carplay_feed(b"/mnt/sd_0/test.wav", tone, 882, 2, 16, 44100)
                expect_pcm(stream, bytes(tone))
                assert stream.read(3528) == bytes(3528)
            mono = (c.c_int32 * 882)(*([65536]*882))
            lab.carplay_feed(b"/mnt/sd_0/test.flac", mono, 882, 1, 32, 44100)
            expect_pcm(stream, b"\1\0"*1764)
            lab.carplay_feed(b"/other/private", tone, 882, 2, 16, 44100)
            assert stream.read(3528) == bytes(3528)
            # Exercise ALSA-sized bursts across a ring wrap and a seek cut.
            burst = (c.c_short * 8192)(*([1234]*8192))
            lab.carplay_feed(b"/mnt/sd_0/test.wav", burst, 4096, 2, 16, 44100)
            expect_pcm(stream, bytes(burst)[:3528])
            lab.carplay_flush()
            lab.carplay_feed(b"/mnt/sd_0/next.wav", tone, 882, 2, 16, 44100)
            # The worker can already have sent a tick before the cut.
            for _ in range(3):
                block = stream.read(3528)
                if block == bytes(tone):
                    break
                assert block in (bytes(burst)[:3528], bytes(3528))
            else:
                raise AssertionError("old PCM still queued after seek")
            stream.close()
        import sys
        if "--browser" in sys.argv:
            from playwright.sync_api import sync_playwright
            with sync_playwright() as pw:
                browser = pw.chromium.launch(executable_path="/usr/bin/chromium", args=["--no-proxy-server"])
                page = browser.new_page(locale="pt-BR")
                external = []
                def local_only(route):
                    if urllib.parse.urlsplit(route.request.url).netloc == u.netloc:
                        return route.continue_()
                    external.append(route.request.url)
                    route.abort()
                page.route("**/*", local_only)
                page.goto(url.value.decode())
                assert page.locator('#test').count() == 0
                assert page.title() == "Sonix CarPlay"
                page.locator("#play").click()
                page.wait_for_function("document.querySelector('#status').innerText.includes('Conectado')")
                for i in range(16):
                    lab.carplay_feed(b"/data/mnt/sd_0/tone.flac", decoded, 4096, 2, 16, 44100)
                    time.sleep(4096/44100)
                assert 'Reproduzindo' in page.locator("#status").inner_text()
                high = (c.c_int32 * 19200)(*(int(2**29*math.sin(2*math.pi*500*(i//2)/96000)) for i in range(19200)))
                for _ in range(12):
                    lab.carplay_feed(b"/mnt/sd_0/test.flac", high, 9600, 2, 32, 96000)
                    time.sleep(.1)
                assert page.evaluate("current.rate===96000 && current.bits===32")
                assert "Reproduzindo" in page.locator("#status").inner_text()
                page.wait_for_function("document.querySelector('#status').innerText.includes('Conectado')")
                # Force a stream replacement. Recovery must reuse the unlocked context.
                page.evaluate("window.savedCtx=current.ctx;window.savedSession=current")
                probe = Stream()
                probe.close()
                page.wait_for_function("current && current!==window.savedSession && current.ctx===window.savedCtx && !current.ctrl.signal.aborted && document.querySelector('#status').innerText.includes('Conectado')", timeout=8000)
                page.evaluate("current.ctx.suspend()")
                page.evaluate("window.dispatchEvent(new Event('pageshow'))")
                page.wait_for_function("current.ctx.state==='running'")
                page.locator("#play").click()
                assert 'Reproduzir' in page.locator("#play").inner_text()
                assert page.url.endswith('/app/')
                assert get('/app/icon.png').read().startswith(b'\x89PNG')
                shortcut = page.url
                browser.close()
                def standalone():
                    app = pw.chromium.launch_persistent_context(
                        tmp+'/app', executable_path="/usr/bin/chromium", args=["--no-proxy-server"],
                        locale="pt-BR", is_mobile=True, viewport={"width":390,"height":844})
                    app.route("**/*", local_only)
                    app.add_init_script("Object.defineProperty(navigator,'standalone',{value:true})")
                    tab = app.new_page()
                    tab.goto(shortcut)
                    return app, tab
                browser, page = standalone()
                lab.carplay_pin.restype = c.c_char_p
                page.fill('#pin', lab.carplay_pin().decode())
                page.click('#pair button')
                page.wait_for_function("!document.querySelector('#play').disabled")
                assert browser.cookies()[0]['httpOnly']
                browser.close()
                lab.carplay_stop()
                assert lab.carplay_start(u.hostname.encode(), url, len(url))
                assert urllib.parse.urlsplit(url.value.decode()).netloc == u.netloc
                get(u.path+'live.pcm', 404).close()
                browser, page = standalone()
                page.wait_for_function("!document.querySelector('#play').disabled")
                assert page.is_hidden('#pair')
                assert page.url == shortcut
                page.locator('#play').click()
                page.wait_for_function("document.querySelector('#status').innerText.includes('Conectado')")
                lab.carplay_stop()
                assert lab.carplay_start(u.hostname.encode(), url, len(url))
                page.wait_for_function("p=>base===p && current && current.rate===44100",
                                       arg=urllib.parse.urlsplit(url.value.decode()).path, timeout=10000)
                page.locator('#play').click()
                lab.carplay_stop()
                assert lab.carplay_forget()
                assert lab.carplay_start(u.hostname.encode(), url, len(url))
                page.reload()
                page.wait_for_selector('#pin')
                print("PASS pairing, restart, stale QR rejection and revocation")
                assert not external, external
                browser.close()
                print("PASS standalone cold start, browser, decoded FLAC, Web Audio output, pause and stop")
    finally:
        lab.carplay_stop()
    assert lab.carplay_start(u.hostname.encode(), url, len(url))
    assert urllib.parse.urlsplit(url.value.decode()).path != u.path
    lab.carplay_stop()
    print("PASS local receiver, isolation, diagnostics, PCM, silence, reconnect, token rotation")
