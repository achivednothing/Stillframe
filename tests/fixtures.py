"""Generate synthetic footage; never touch a user's library or overwrite existing files."""
from pathlib import Path
import subprocess as sp

base = Path(__file__).resolve().parents[1] / 'build' / 'fixtures'
base.mkdir(parents=True, exist_ok=True)


def make(name, *args):
    out = base / name
    if not out.exists():
        sp.run(['ffmpeg', '-v', 'error', '-nostdin', '-n', *args, out], check=True)


def video(name, pattern, seconds, codec, *extra):
    make(name, '-f', 'lavfi', '-i', pattern, '-f', 'lavfi', '-i', 'anullsrc=r=48000:cl=stereo',
         '-t', seconds, '-c:v', codec, *extra, '-c:a', 'aac', '-shortest')


video('motion.mp4', 'testsrc2=s=2560x1440:r=60', '25', 'h264_nvenc', '-preset', 'p4', '-b:v', '35M',
      '-maxrate', '48M', '-bufsize', '70M', '-g', '120', '-color_primaries', 'bt709',
      '-colorspace', 'bt709', '-color_trc', 'bt709')
video('Bars 24 & č.mp4', 'smptebars=size=2560x1440:rate=24', '3', 'h264_nvenc', '-pix_fmt', 'yuv420p',
      '-b:v', '8M')
make('color.png', '-i', base / 'Bars 24 & č.mp4', '-frames:v', '1', '-update', '1')
make('Silent audio.m4a', '-i', base / 'motion.mp4', '-vn', '-acodec', 'copy')
make('černá & bílá.mp4', '-i', base / 'motion.mp4', '-an', '-t', '4', '-c:v', 'copy')
make('main10.mkv', '-i', base / 'motion.mp4', '-t', '18', '-c:v', 'hevc_nvenc', '-preset', 'p4',
     '-profile:v', 'main10', '-pix_fmt', 'p010le', '-b:v', '25M', '-g', '120', '-c:a', 'copy')
make('av1.mkv', '-i', base / 'motion.mp4', '-t', '18', '-c:v', 'av1_nvenc', '-preset', 'p4',
     '-b:v', '25M', '-g', '120', '-c:a', 'copy')
