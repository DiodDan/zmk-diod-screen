"""Render tools/preview.c frames: PNG at 1:1 and 6x, a montage and GIFs (with ffmpeg).
Usage: python3 tools/preview.py [out_dir]     (default build/preview)
       python3 tools/preview.py --docs        (also refresh docs/screens.gif for the README)"""
import shutil, subprocess as sp, sys, tempfile, zlib, struct
from pathlib import Path
root = Path(__file__).resolve().parents[1]
docs = '--docs' in sys.argv
args = [a for a in sys.argv[1:] if a != '--docs']
out = Path(args[0] if args else root / 'build/preview')
out.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory() as t:
    exe = t + '/preview'
    sp.run(['cc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-Isrc', 'tools/preview.c',
            'src/diod_render.c', 'src/diod_font.c', '-o', exe], cwd=root, check=True)
    lines = sp.check_output([exe]).decode().splitlines()
ON, OFF, GRID, BG = b'\xe6\xf3\xff', b'\x02\x03\x05', b'\x16\x1b\x26', b'\x14\x12\x1e'
def write(path, px):
    h, w = len(px), len(px[0])
    raw = b''.join(b'\x00' + b''.join(r) for r in px)
    def chunk(k, d): return struct.pack('>I', len(d)) + k + d + struct.pack('>I', zlib.crc32(k + d))
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
                     + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))
def scaled(rows, k, grid=False):
    px = []
    for r in rows:
        for j in range(k):
            line = []
            for c in r:
                for i in range(k):
                    edge = grid and (i == k - 1 or j == k - 1)
                    line.append(ON if c == '1' else (GRID if edge else OFF))
            px.append(line)
    return px
def montage(cols_rows, path, k=4, gap=16):
    cols = [scaled(r, k) for r in cols_rows]
    h = len(cols[0])
    px = [[BG] * gap for _ in range(h + 2 * gap)]
    for c in cols:
        for y in range(h + 2 * gap):
            px[y] += (c[y - gap] if gap <= y < gap + h else [BG] * len(c[0])) + [BG] * gap
    write(path, px)
frames, i = {}, 0
while i < len(lines):
    _, name, w, h = lines[i].split(); h = int(h)
    frames[name] = lines[i + 1:i + 1 + h]; i += 1 + h
stills = [n for n in frames if not n.startswith('seq-')]
for n in stills:
    write(out / f'{n}.png', scaled(frames[n], 1))
    write(out / f'{n}@6x.png', scaled(frames[n], 6, True))
montage([frames[n] for n in stills], out / 'montage.png', k=4)
def seq(prefix):
    return [frames[n] for n in sorted(n for n in frames if n.startswith(prefix))]
def gif(columns, path, k=4, gap=16):
    ff = shutil.which('ffmpeg')
    if not ff:
        return
    n = max(len(c) for c in columns)
    columns = [c + [c[-1]] * (n - len(c)) for c in columns]
    with tempfile.TemporaryDirectory() as t:
        for j in range(n):
            montage([c[j] for c in columns], Path(t) / f'{j:04d}.png', k, gap)
        sp.run([ff, '-loglevel', 'error', '-y', '-framerate', '25', '-i', f'{t}/%04d.png',
                '-vf', 'split[a][b];[a]palettegen=max_colors=8[p];[b][p]paletteuse',
                '-loop', '0', str(path)], check=True)
gif([seq('seq-bootL-'), seq('seq-bootR-')], out / 'boot.gif')
gif([seq('seq-layers-')], out / 'layers.gif', k=5)
gif([seq('seq-mods-')], out / 'mods.gif', k=5)
gif([seq('seq-robot-')], out / 'robot.gif', k=5)
gif([seq('seq-stats-')], out / 'stats.gif', k=5)
gif([seq('seq-saverL-'), seq('seq-saverR-')], out / 'screensaver.gif')
gif([seq('seq-eclipseL-'), seq('seq-eclipseR-')], out / 'eclipse.gif')
def looped(prefix, n):
    c = seq(prefix)
    return [c[j % len(c)] for j in range(n)]
if docs:
    (root / 'docs').mkdir(exist_ok=True)
    gif([looped(f'seq-{p}-', 280) for p in ('bootL', 'layers', 'robot', 'stats', 'saverR', 'eclipseR')], root / 'docs/screens.gif', k=3, gap=20)
print('wrote', out)
