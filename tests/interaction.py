"""Send messages only to the new, PID-checked test window."""
from playback import APP, ROOT, Player, verify
import sys

if not APP.is_file():
    sys.exit('FAIL: no GUI to operate')
fixtures = ROOT/'build'/'fixtures'
with Player() as p:
    assert not p.until(lambda r: not r['loaded'])['error']
with Player(fixtures/'motion.mp4') as p:
    p.until(lambda r: r['pos'] > 1)
    p.key('P')
    p.until(lambda r: r['adjust'])
    p.key('3')
    start = p.until(lambda r: r['limit'] == 30 and abs(r['filtered'] - 30) < .1 and r['pos'] > 3)
    end = p.until(lambda r: r['ms'] - start['ms'] >= 3000)
    print('30 FPS', end, flush=True)
    verify(start, end, 30, 3)
    p.key('0')
    p.until(lambda r: r['limit'] == 0 and abs(r['filtered'] - 60) < .1)
    p.key(32)
    paused = p.until(lambda r: r['paused'])
    p.key(0xDB)
    sat = p.until(lambda r: r['saturation'] == -5)
    assert sat['paused'] and abs(sat['pos'] - paused['pos']) < .08
    p.key('R')
    p.until(lambda r: r['saturation'] == 0)
    p.key('M')
    quiet = p.until(lambda r: r['muted'])
    p.key('M')
    assert p.until(lambda r: not r['muted'])['volume'] == quiet['volume']
    p.key(0x27)
    p.until(lambda r: r['pos'] > paused['pos'] + 4.5)
    p.key('F')
    p.until(lambda r: r['full'])
    p.key(27)
    p.until(lambda r: not r['full'])
    p.key(32)
    p.until(lambda r: not r['paused'])
with Player(fixtures/'černá & bílá.mp4') as p:
    p.until(lambda r: r['ended'])
    p.key(32)
    p.until(lambda r: 0 < r['pos'] < 2 and not r['paused'])
with Player(fixtures/'Silent audio.m4a') as p:
    p.until(lambda r: r['loaded'] and not r['video'] and r['pos'] > .5)
with Player(fixtures/'missing.mp4') as p:
    p.until(lambda r: r['error'] and not r['loaded'])
print('PASS: idle, FPS, pause, saturation, reset, mute, seek, fullscreen, replay, Unicode, audio, missing file')
