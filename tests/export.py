"""Verify files delivered by the same exporter used by the Win32 save dialog."""
from hashlib import sha256
import json
from pathlib import Path
import subprocess as sp
import tempfile
from playback import APP, ROOT

FIX = ROOT / 'build' / 'fixtures'


def run(src, dest, sat=100, fps=60, valid=True):
    original = sha256(src.read_bytes()).digest()
    expected=0 if valid else 3 if dest.exists() else 1
    before=set(dest.parent.iterdir())
    result = sp.run([APP, '--export', src, dest, str(fps), str(sat)], timeout=50)
    assert result.returncode == expected, (result.returncode, src, dest)
    assert set(dest.parent.iterdir()) == before | ({dest} if valid else set())
    assert sha256(src.read_bytes()).digest() == original
    if valid:
        assert dest.is_file() and dest.stat().st_size > 1000, 'No exported MP4'


def check(path, fps, seconds, audio):
    info = json.loads(sp.check_output(['ffprobe', '-v', 'error', '-show_streams', '-of', 'json', path]))
    v = next(s for s in info['streams'] if s['codec_type']=='video')
    assert v['codec_name'] == 'h264' and (v['width'],v['height']) == (2560,1440), v
    assert v['r_frame_rate'] == v['avg_frame_rate'] == f'{fps}/1', v
    times = sp.check_output(['ffprobe','-v','error','-select_streams','v:0','-show_entries',
                             'packet=pts_time','-of','csv=p=0',path],text=True)
    stamps = sorted(float(t) for t in times.splitlines() if t)
    assert len(stamps)==seconds*fps and all(abs(t-i/fps)<.00001 for i,t in enumerate(stamps))
    assert abs(float(v['duration'])-seconds) < .02 and int(v['nb_frames']) == seconds*fps
    tracks = [s for s in info['streams'] if s['codec_type']=='audio']
    assert bool(tracks) == audio
    if audio:
        assert tracks[0]['codec_name']=='aac' and abs(float(tracks[0]['duration'])-seconds)<.06
    raw = sp.check_output(['ffmpeg','-v','error','-ss','1','-i',path,'-frames:v','1',
                           '-vf','scale=160:90','-pix_fmt','rgb24','-f','rawvideo','-'])
    assert len(raw) == 160*90*3
    chroma = sum(max(p)-min(p) for p in zip(raw[0::3],raw[1::3],raw[2::3]))/(160*90)
    print(path.name, v['width'], v['height'], fps, v['nb_frames'], 'frames, audio:', audio,
          'mean RGB spread:',round(chroma,2),flush=True)
    return chroma


with tempfile.TemporaryDirectory(dir=ROOT/'build') as temp:
    folder = Path(temp)
    clip = FIX/'Bars 24 & č.mp4'
    spreads = []
    for value in (0, 50, 100, 150):
        dest = folder/f'video č & {value}.mp4'
        run(clip, dest, value)
        spreads.append(check(dest,60,3,True))
    assert spreads[0]<2 and 20<spreads[1] and spreads[1]+20<spreads[2]<spreads[3]-3,spreads
    image = FIX/'color.png'
    gray = folder/'image.mp4'
    run(image,gray,0)
    assert check(gray,60,5,False)<2
    color = folder/'color.mp4'
    run(image,color,100)
    assert check(color,60,5,False)>80
    for rate in (24,30):
        dst = folder/f'{rate}.mp4'
        run(clip,dst,100,rate)
        check(dst,rate,3,True)
    old = gray.read_bytes()
    run(clip,gray,valid=False)
    assert gray.read_bytes()==old
    run(clip,clip,valid=False)
    for rate,sat in [(0,100),(61,100),(30,300),(-1,5)]:
        run(clip,folder/'invalid.mp4',sat,rate,False)
    run(FIX/'Silent audio.m4a',folder/'invalid.mp4',valid=False)
    assert not (folder/'invalid.mp4').exists() and not any(p.is_dir() for p in folder.iterdir())
    print('PASS: CFR, audio, image duration, saturation, invalid input, no overwrites or leftover files')
