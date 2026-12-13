"""Install just the pinned encoder and its license in out/."""
from hashlib import sha256
from pathlib import Path
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]
NAME = 'ffmpeg-n8.1.4-18-g22b33bc196-win64-gpl-8.1'
URL = ('https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/download/'
       f'autobuild-2026-12-13-12-49/{NAME}.zip')
ARCHIVE = 'ab2f95ab1fe100c4ae81d638488ac80a433265af9f68fefbe4113f64cdffe4dc'
FILES = {
    'bin/ffmpeg.exe': ('ffmpeg.exe', 'ddb7817a88f13915de413ec160bd8705200e163c34bad229860b0d4a0ecf385b'),
    'LICENSE.txt': ('FFmpeg-LICENSE.txt', '8ceb4b9ee5adedde47b31e975c1d90c73ad27b6b165a1dcd80c7c545eb65b903'),
}
archive = ROOT / 'build' / 'ffmpeg.zip'


def valid(path, digest):
    if not path.is_file():
        return False
    check = sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda: f.read(1024*1024), b''):
            check.update(chunk)
    return check.hexdigest() == digest


out = ROOT / 'out'
if not all(valid(out / name, digest) for name, digest in FILES.values()):
    out.mkdir(exist_ok=True)
    archive.parent.mkdir(exist_ok=True)
    if not valid(archive, ARCHIVE):
        with urllib.request.urlopen(URL, timeout=90) as response, archive.open('wb') as f:
            while chunk := response.read(1024*1024):
                f.write(chunk)
                if f.tell() > 200_000_000:
                    raise SystemExit('Unexpected encoder download size.')
    if not valid(archive, ARCHIVE):
        raise SystemExit('Unexpected FFmpeg archive hash.')
    with zipfile.ZipFile(archive) as z:
        for src, (name, digest) in FILES.items():
            data = z.read(f'{NAME}/{src}')
            if sha256(data).hexdigest() != digest:
                raise SystemExit('Unexpected FFmpeg payload hash.')
            (out / name).write_bytes(data)
print('Verified FFmpeg encoder and license.')
