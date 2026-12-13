"""Fetch the pinned x64 SDK into build/. No package manager or global install."""
from hashlib import sha256
from pathlib import Path
import os
import subprocess
import urllib.request

URL = ('https://github.com/shinchiro/mpv-winbuild-cmake/releases/download/'
       '20261210/mpv-dev-x86_64-20261210-git-afd386480c.7z')
ARCHIVE = '9f7cb0c52e4e1297aa5ab2e33fe59273b81646a8d93b9361042d8d4c875d3af5'
FILES = {
    'libmpv-2.dll': '0cdea144d82472c0fa7b74e6184d30cbea123d2bcad9f4f8dec9bded4fccb62a',
    'include/mpv/client.h': 'ba4e134b75ad48ccda90c56292b04a5222b815795682bfb946300ab6edbbb12a',
}
sdk = Path(__file__).resolve().parents[1] / 'build' / 'mpv'
archive = sdk.parent / 'mpv.7z'


def valid(path, digest):
    return path.is_file() and sha256(path.read_bytes()).hexdigest() == digest


def ready():
    return all(valid(sdk / f, digest) for f, digest in FILES.items())


if not ready():
    sdk.mkdir(parents=True, exist_ok=True)
    if not valid(archive, ARCHIVE):
        with urllib.request.urlopen(URL, timeout=60) as response:
            data = response.read(33_000_000)
        if sha256(data).hexdigest() != ARCHIVE:
            raise SystemExit('Unexpected mpv archive hash; not extracting.')
        archive.write_bytes(data)
    tar = Path(os.environ['SystemRoot']) / 'System32' / 'tar.exe'
    subprocess.run([tar, '-xf', archive, '-C', sdk, *FILES], check=True)
    if not ready():
        raise SystemExit('mpv SDK verification failed.')
print('Verified libmpv and client API header.')
