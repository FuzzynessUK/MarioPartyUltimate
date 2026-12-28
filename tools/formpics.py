"""formpics.py GAME DIR OUT.png [files in hex...]: the textures (BMP1) in a directory's models, and their names"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpfs
from sprites import ROM
from PIL import Image, ImageDraw
def chunks(x):
    p = 8
    if x[8:12] == b'HBIN': p = 12
    while p + 8 <= len(x):
        n = int.from_bytes(x[p + 4:p + 8], 'big'); yield x[p:p + 4], x[p + 8:p + 8 + n], p
        p += 8 + n + (n & 1)
if __name__ == "__main__":
    g, d = int(sys.argv[1]), int(sys.argv[2], 16); rom = open(ROM[g], "rb").read()
    n = len(mpfs.table(rom, mpfs.table(rom, mpfs.FS[g])[d]))
    want = [int(v, 16) for v in sys.argv[4:]] or range(n)
    for f in want:
        x = mpfs.read(rom, mpfs.FS[g], d, f)
        if x[:4] != b'FORM': continue
        cs = list(chunks(x)); print('%X' % f, ' '.join('%s:%d' % (c.decode('latin1'), len(b)) for c, b, _ in cs))
        for c, b, _ in cs:
            if c == b'STRG': print('   ', b[:160])
            if c in (b'BMP1', b'PAL1'): print('   ', c.decode(), b[:24].hex(' ', 2))
