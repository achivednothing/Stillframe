"""Exercise the optimized GUI itself. Opt-in diagnostics go to the inherited pipe only."""
import ctypes as c
from ctypes import wintypes as w
import json
from pathlib import Path
import queue
import subprocess as sp
import sys
import threading
import time

ROOT = Path(__file__).resolve().parents[1]
if not __debug__:
    raise SystemExit('Run tests without Python optimization.')
APP = ROOT / 'out' / 'Stillframe.exe'
USER = c.windll.user32
USER.GetWindowThreadProcessId.argtypes = [w.HWND, c.POINTER(w.DWORD)]
USER.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]


def verify(first, last, expected, length):
    assert last['width'] == 2560 and last['height'] == 1440, last
    assert last['hw'] == 'd3d11va' and last['vo'] == 'gpu-next', last
    assert abs(last['fps'] - 60) < .1 and abs(last['filtered'] - expected) < .8, last
    assert last['decoder'] == first['decoder'] >= 0 and last['drops'] == first['drops'] >= 0, last
    elapsed = (last['ms'] - first['ms']) / 1000
    assert elapsed >= length and abs((last['pos'] - first['pos']) - elapsed) < .15, last
    assert last['speed'] == 1 and last['saturation'] == 0 and not last['error'], last
    return elapsed


class Player:
    def __init__(self, path=None):
        self.events = queue.Queue()
        self.last = None
        self.proc = sp.Popen([APP, '--probe'] + ([path] if path else []), stdout=sp.PIPE,
                             stdin=sp.DEVNULL, stderr=sp.DEVNULL, text=True, encoding='utf8')
        def read():
            assert self.proc.stdout is not None
            for line in self.proc.stdout:
                self.events.put(json.loads(line))
            self.events.put(None)
        threading.Thread(target=read, daemon=True).start()

    def until(self, condition, timeout=7):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            try:
                self.last = self.events.get(timeout=.5)
            except queue.Empty:
                continue
            assert self.last, ('unexpected exit', self.proc.poll())
            if condition(self.last):
                return self.last
        raise AssertionError(('timeout', self.last))

    def send(self, msg, wp=0, lp=0):
        assert self.last is not None
        hwnd = self.last['hwnd']
        pid = w.DWORD()
        USER.GetWindowThreadProcessId(hwnd, c.byref(pid))
        assert pid.value == self.proc.pid and USER.IsWindowVisible(hwnd)
        assert USER.PostMessageW(hwnd, msg, wp, lp)

    def key(self, key):
        self.send(0x100, key if isinstance(key, int) else ord(key))

    def __enter__(self):
        return self

    def __exit__(self, *_):
        try:
            if self.proc.poll() is None and self.last:
                self.send(0x10)
            assert self.proc.wait(4) == 0
        finally:
            if self.proc.poll() is None:
                self.proc.kill()
                self.proc.wait()


def measure(path, seconds):
    with Player(path) as player:
        start = player.until(lambda s: s['pos'] > 2 and s['filtered'] > 0)
        def reached(s):
            assert s['loaded'] and not s['paused'] and not s['error']
            assert abs(s['avsync']) < .15 and abs(s['filtered'] - 60) < .8, s
            assert abs(s['pos']-start['pos']-(s['ms']-start['ms'])/1000)<.18, s
            return s['ms'] - start['ms'] >= seconds*1000
        end = player.until(reached, seconds+3)
        elapsed = verify(start, end, 60, seconds)
        for field in ('drops','decoder','pos','filtered','width'):
            bad = dict(end)
            bad[field] += 5
            try:
                verify(start, bad, 60, seconds)
            except AssertionError:
                continue
            raise AssertionError('checker accepted invalid '+field)
        print(path.name, round(elapsed, 2), 's; baseline', start['drops'], start['decoder'],
              'last sample', end, flush=True)


if __name__ == '__main__':
    if not APP.is_file():
        sys.exit('FAIL: no playable Stillframe application')
    measure(Path(sys.argv[1]).resolve(), float(sys.argv[2]) if len(sys.argv)>2 else 10)
