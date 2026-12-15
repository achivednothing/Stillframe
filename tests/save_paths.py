"""Exercise real export destinations with a local synthetic video and no user media."""
from pathlib import Path
import hashlib
import json
import subprocess as sp
import tempfile
from playback import APP, ROOT


def verify(source, request, saved, rate, saturation):
    p = sp.run([APP, '--export', source, request, str(rate), str(saturation)], timeout=60)
    assert p.returncode == 0 and saved.is_file(), (p.returncode, request, saved)
    info = json.loads(sp.check_output(['ffprobe', '-v', 'error', '-count_frames', '-show_streams',
                                       '-of', 'json', saved]))
    video, audio = info['streams']
    assert video['codec_name'] == 'h264' and video['avg_frame_rate'] == f'{rate}/1'
    assert int(video['nb_read_frames']) == rate * 2 and audio['codec_name'] == 'aac'
    assert (video['width'], video['height']) == (1080, 1080)
    return hashlib.sha256(saved.read_bytes()).digest()


with tempfile.TemporaryDirectory(dir=ROOT/'build') as temp:
    folder = Path(temp) / 'Sample videos'
    folder.mkdir()
    src = folder / 'Square - text.mp4'
    sp.run([APP.parent / 'ffmpeg.exe', '-nostdin', '-n', '-v', 'error', '-f', 'lavfi', '-i',
            'testsrc2=s=1080x1080:r=30', '-f', 'lavfi', '-i', 'anullsrc=r=44100:cl=stereo',
            '-t', '2', '-c:v', 'libx264', '-preset', 'ultrafast', '-c:a', 'aac', src], check=True)
    original = hashlib.sha256(src.read_bytes()).digest()
    for rate, sat in ((60, 200), (30, 100)):
        bare = folder / f'Color {sat}% - {rate}fps'
        saved = bare.with_suffix('.mp4')
        output = verify(src, bare, saved, rate, sat)
        assert not bare.exists()
        for dest in (bare, saved, src):
            assert sp.run([APP, '--export', src, dest, str(rate), str(sat)], timeout=10).returncode == 3
        assert hashlib.sha256(saved.read_bytes()).digest() == output
        assert hashlib.sha256(src.read_bytes()).digest() == original
    assert not list(folder.glob('.stillframe-*'))
    print('PASS: square 30 fps + stereo AAC, 60/200 and 30/100, implicit extension and no overwrites')
