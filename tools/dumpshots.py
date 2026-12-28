"""Reads RT64's frame dump (RT64_FRAME_DUMP=<dir>, rt64_frame_dump.h) and writes PNGs of chosen moments.

Usage: dumpshots.py <dumpdir> <outdir> [--every SECONDS] [--at S1,S2,...] [--last]
  Times are seconds after the first frame in the dump. --last also writes the final frame.
"""
import os, struct, sys, argparse
import zstandard
from PIL import Image

MAGIC, MAGICZ = 0x44465452, 0x5A465452

def frames(path):
    d = zstandard.ZstdDecompressor()
    prev = None
    with open(path, 'rb') as f:
        while True:
            h = f.read(40)
            if len(h) < 40:
                return
            magic, w, hgt, idx, cnt, dropped, pid, tms = struct.unpack('<6IQQ', h)
            n = w * hgt * 3
            if magic == MAGIC:
                rgb = f.read(n)
            elif magic == MAGICZ:
                size, delta = struct.unpack('<II', f.read(8))
                data = d.decompress(f.read(size), max_output_size=n)
                if delta and prev is not None and len(prev) == n:
                    import numpy as np
                    rgb = ((np.frombuffer(data, np.uint8) + np.frombuffer(prev, np.uint8)) & 0xFF).astype(np.uint8).tobytes()
                else:
                    rgb = data
            else:
                raise SystemExit('bad magic %x' % magic)
            if len(rgb) < n:
                return
            prev = rgb
            yield tms, w, hgt, rgb

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('dump'); ap.add_argument('out')
    ap.add_argument('--every', type=float, default=0)
    ap.add_argument('--at', default='')
    ap.add_argument('--last', action='store_true')
    ap.add_argument('--atms', default='', help='absolute times, ms since 1970')
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    want = sorted(float(x) for x in a.at.split(',') if x)
    wantms = sorted(int(x) for x in a.atms.split(',') if x)
    t0 = None; nxt = 0.0; last = None; k = 0
    for tms, w, h, rgb in frames(os.path.join(a.dump, 'frames.bin')):
        if t0 is None:
            t0 = tms
        t = (tms - t0) / 1000.0
        take = False
        if a.every and t >= nxt:
            take = True; nxt = t + a.every
        while want and t >= want[0]:
            want.pop(0); take = True
        while wantms and tms >= wantms[0]:
            wantms.pop(0); take = True
        if take:
            k += 1
            Image.frombytes('RGB', (w, h), rgb).save(os.path.join(a.out, 'f%03d_%06.1fs.png' % (k, t)))
        last = (t, w, h, rgb)
    if a.last and last:
        t, w, h, rgb = last
        Image.frombytes('RGB', (w, h), rgb).save(os.path.join(a.out, 'last_%06.1fs.png' % t))
    print('wrote', k + (1 if a.last and last else 0), 'frames; dump spans', round(last[0], 1) if last else 0, 's')

if __name__ == '__main__':
    main()
