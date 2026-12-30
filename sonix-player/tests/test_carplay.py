"""Run python3 tests/test_carplay.py on a host with an RFC1918 interface."""
import ctypes as c
import http.client
import math
from pathlib import Path
import subprocess
import tempfile
import urllib.parse

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    so = tmp + "/lab.so"
    subprocess.run(["gcc", "-shared", "-fPIC", "-pthread", "-Wall", "-Wextra", "-Werror",
                    "-I.", "src/system/net/carplay.c", "-xc", "-", "-o", so],
                   input=b'const char *storage_sd_root(void){return "/sd";}', cwd=root, check=True)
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

    def connect():
        response = get(u.path + "live.wav")
        data = response.read(44)
        assert data[:4] == b"RIFF" and data[36:40] == b"data"
        assert int.from_bytes(data[24:28], "little") == 44100
        assert response.read(3528) == bytes(3528)
        return response

    def expect_pcm(stream, expected):
        # Scheduling can insert silent ticks before the test producer runs.
        for _ in range(8):
            block = stream.read(3528)
            if block == expected:
                return
            assert block == bytes(3528)
        raise AssertionError("no PCM received")

    try:
        assert b"live.wav" in get(u.path).read()
        for path in ["/", "/live.wav", u.path+"../", u.path+"sd/file"]:
            get(path, 404).close()
        assert get(u.path+"live.wav", 206, {"Range": "bytes=0-1"}).read() == b"RI"
        for attempt in range(2):
            stream = connect()
            for freq in [440, 880, 440, 660]:
                tone = (c.c_short * 1764)(*(int(4000*math.sin(i*freq*math.pi/44100)) for i in range(1764)))
                lab.carplay_feed(b"/sd/test.wav", tone, 882, 2, 16, 44100)
                expect_pcm(stream, bytes(tone))
                assert stream.read(3528) == bytes(3528)
            mono = (c.c_int32 * 882)(*([65536]*882))
            lab.carplay_feed(b"/sd/test.flac", mono, 882, 1, 32, 44100)
            expect_pcm(stream, b"\1\0"*1764)
            lab.carplay_feed(b"/other/private", tone, 882, 2, 16, 44100)
            assert stream.read(3528) == bytes(3528)
            # Exercise ALSA-sized bursts across a ring wrap and a seek cut.
            burst = (c.c_short * 8192)(*([1234]*8192))
            lab.carplay_feed(b"/sd/test.wav", burst, 4096, 2, 16, 44100)
            expect_pcm(stream, bytes(burst)[:3528])
            lab.carplay_flush()
            lab.carplay_feed(b"/sd/next.wav", tone, 882, 2, 16, 44100)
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
                page = browser.new_page()
                page.goto(url.value.decode())
                page.locator("button").click()
                page.wait_for_function("document.querySelector('audio').currentTime > 1", timeout=8000)
                page.locator("button").click()
                assert page.locator("audio").evaluate("a=>a.paused")
                browser.close()
                print("PASS browser play and stop")
    finally:
        lab.carplay_stop()
    assert lab.carplay_start(u.hostname.encode(), url, len(url))
    assert urllib.parse.urlsplit(url.value.decode()).path != u.path
    lab.carplay_stop()
    print("PASS local receiver, isolation, probe, PCM, silence, reconnect, token rotation")
