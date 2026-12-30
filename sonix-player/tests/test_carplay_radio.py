"""python3 tests/test_carplay_radio.py /path/to/shine-v4.0.1 [seconds]"""
import array
import cmath
import ctypes as c
import hashlib
import http.client
import math
import os
from pathlib import Path
import resource
import secrets
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
shine = Path(sys.argv[1]).resolve() / 'src/lib'
duration = int(sys.argv[2]) if len(sys.argv) > 2 else 20
assert duration >= 20
with tempfile.TemporaryDirectory() as tmp:
    so = tmp + '/radio.so'
    shutil.copy(shine/'resample.h', tmp+'/shine_resample.h')
    subprocess.run(['gcc', '-O2', '-shared', '-fPIC', '-pthread', '-I.', '-I'+tmp, '-I'+str(shine),
                    '-DSONIX_SHINE', f'-DCARPLAY_PAIR_FILE="{tmp}/key"', 'src/system/net/carplay.c',
                    'src/system/core/md5.c', 'src/system/audio/decimate.c', *shine.glob('*.c'),
                    '-xc', '-', '-lm', '-o', so], input=b'const char *storage_sd_root(void){return "/mnt/sd_0";}',
                   cwd=root, check=True)
    lib = c.CDLL(so)
    lib.carplay_radio_password.restype = c.c_char_p
    url = c.create_string_buffer(128)
    assert any(lib.carplay_start(ip, url, len(url)) for ip in subprocess.check_output(['hostname','-I']).split())
    base = urllib.parse.urlsplit(url.value.decode())
    password = lib.carplay_radio_password()
    assert len(password) == 16

    def request(path, method='GET', status=200, headers=None):
        conn = http.client.HTTPConnection(base.netloc, timeout=5)
        conn.request(method, path, headers=headers or {})
        response = conn.getresponse()
        assert response.status == status, (method, response.status, status)
        return response

    def rest(action, secret=password, expected='ok'):
        salt = secrets.token_hex(8)
        digest = hashlib.md5(secret+salt.encode()).hexdigest()
        r = request(f'/rest/{action}.view?u=sonix&v=1.13.0&c=Amperfy&t={digest}&s={salt}')
        data = ET.fromstring(r.read())
        assert data.attrib['status'] == expected
        return data

    def login():
        # BackendProxy.login downloads the base URL before choosing an API.
        # SubsonicServerApi then probes version and validates the account.
        assert request('/').read() == b'Sonix'
        rest('ping')
        rest('ping')

    def discover():
        xml = rest('getInternetRadioStations')
        assert len(xml[0]) == 1 and xml[0][0].attrib['name'] == 'Sonix CarPlay'
        stream = urllib.parse.urlsplit(xml[0][0].attrib['streamUrl'])
        assert stream.netloc == base.netloc and stream.scheme == 'http'
        return stream.path

    login()
    request('/mnt/sd_0/', status=404).close()
    assert ET.fromstring(request('/rest/getInternetRadioStations.view').read()).attrib['status'] == 'failed'
    rest('getInternetRadioStations', b'wrong', 'failed')
    rest('stream', expected='failed')
    for action in ('getGenres','getArtists','getAlbumList2','getPlaylists','getPodcasts',
                   'getMusicFolders','getStarred2','search3'):
        assert len(rest(action)[0]) == 0
    path = discover()
    assert request(path,'HEAD').getheader('Content-Type') == 'audio/mpeg'
    lib.carplay_stop()
    assert lib.carplay_start(base.hostname.encode(), url, len(url))
    login()
    assert discover() == path
    print('PASS XML, auth, isolated catalog, cold start')
    rates = [44100,96000,88200,48000]
    tones = {(rate,f): (c.c_int32*(rate//5))(*(int(2**28*math.sin(2*math.pi*f*(i//2)/rate))
             for i in range(rate//5))) for rate in rates for f in (440,880)}
    def produce():
        for i in range(duration*10):
            phase = i%200
            rate = rates[(phase//50)%4]
            if phase in (40,50,100,150):
                lib.carplay_flush()
            if not 40 <= phase < 50:
                lib.carplay_feed(b'/mnt/sd_0/test.flac',tones[rate,440 if phase<100 else 880],rate//10,2,32,rate)
            time.sleep(max(0, start+(i+1)*.1-time.monotonic()))

    # AudioStreaming 1.4.5 RemoteAudioSource.initialRequest cancels after
    # parsing headers, then opens another GET with no Range at offset zero.
    headers = {'Accept':'*/*', 'Icy-MetaData':'1', 'Accept-Encoding':'identity'}
    def probe():
        response = request(path, headers={**headers, 'Range':'bytes=0-1'})
        assert response.getheader('Content-Type') == 'audio/mpeg'
        assert response.getheader('Accept-Ranges') == 'none'
        response.close()
    probe()
    r = request(path, headers=headers)
    assert r.getheader('icy-br') == '192'
    assert r.getheader('icy-metaint') is None
    start = time.monotonic()
    cpu = time.process_time()
    worker = threading.Thread(target=produce)
    worker.start()
    audio = bytearray()
    for index in range(10*duration):
        chunk = r.read(2400)
        assert len(chunk)==2400
        if not index:
            print('First 2400 B ms',round(1000*(time.monotonic()-start)))
        if index < 200:
            audio.extend(chunk)
        if index == 10:
            probe()  # A metadata probe must not steal the active stream.
        if index == 120:
            time.sleep(.6)
        if index == 160:
            assert discover() == path
    worker.join()
    print('Elapsed', time.monotonic()-start, 'CPU s', time.process_time()-cpu,
          'RSS KiB incl. Python',resource.getrusage(resource.RUSAGE_SELF).ru_maxrss)
    r.close()
    # Also exercise a native HTTP demuxer + decoder against the live URL.
    # Restrict FFmpeg to this local synthetic server. Never log its URL.
    probe()
    player = subprocess.Popen(['ffmpeg','-nostdin','-v','quiet','-protocol_whitelist','http,tcp',
        '-probesize','8192','-analyzeduration','200000','-i','http://'+base.netloc+path,
        '-t','2','-ac','1','-ar','44100','-f','s16le','-'], stdout=subprocess.PIPE,
        env={k:v for k,v in os.environ.items() if not k.lower().endswith("proxy")})
    try:
        for _ in range(45):
            lib.carplay_feed(b'/mnt/sd_0/test.flac',tones[44100,440],4410,2,32,44100)
            time.sleep(.1)
        decoded = array.array('h', player.communicate(timeout=6)[0])
        assert player.returncode == 0 and len(decoded) == 88200 and max(decoded)>1000
        print('PASS live HTTP MP3 decoding, 88200 samples')
    finally:
        if player.poll() is None:
            player.kill()
            player.wait()
    lib.carplay_stop()
    assert lib.carplay_forget()
    assert lib.carplay_start(base.hostname.encode(), url, len(url))
    rest('ping',expected='failed')
    request(path,status=404).close()
    lib.carplay_stop()
    # A live recording can end mid-frame. Check every header up to the cut.
    end = 0
    while end + 4 <= len(audio):
        assert audio[end:end+2] in (b'\xff\xfb', b'\xff\xfa')
        assert audio[end+2] >> 2 == 0x2c  # MPEG-1 Layer III, 192 kb/s at 44100 Hz
        size = 144*192000//44100 + ((audio[end+2] >> 1) & 1)
        if end+size > len(audio):
            break
        end += size
    print('Final partial frame bytes',len(audio)-end)
    del audio[end:]
    pcm = array.array('h', subprocess.check_output(['ffmpeg','-v','error','-f','mp3','-i','-',
                      '-ac','1','-f','s16le','-'],input=audio))
    for second, hz in [(1,440),(6,440),(11,880),(17,880)]:
        window = pcm[second*44100:(second+1)*44100]
        # A lossy codec and gaps can create extra zero crossings. Measure
        # energy at the two injected frequencies instead.
        def magnitude(freq):
            step = cmath.exp(2j*math.pi*freq/44100)
            value = 0j
            for sample in window:
                value = value*step + sample
            return abs(value)/len(window)
        assert magnitude(hz) > 900 and magnitude(hz) > 10*magnitude(1320-hz)
    assert max(map(abs,pcm[190000:215000])) < 30
    print('PASS MP3, pause, seek, rate switches, reconnect and revocation')
