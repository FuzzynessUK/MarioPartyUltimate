"""Contact sheet of a game's sprite files: sprites.py GAME(2|3) DIR FIRST LAST OUT.png [WxH]  (frame 0 of each; numbers in hex)"""
import sys, struct, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpfs
from PIL import Image, ImageDraw
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROM = {2: R + "/game/mp2/marioparty2.n64.us.1.0.z64", 3: R + "/testrun/marioparty3.n64.us.1.0.z64"}
def picture(x):
    if x[:4] != b"\0\0\0\x20": return None
    pix, pal = struct.unpack(">II", x[8:16]); bpp = x[0x18 + 1]; 
    at, w, h = struct.unpack(">IHH", x[0x20:0x28]); n = x[0x1a]
    if w > 400 or h > 400 or bpp not in (4, 8): return None
    c = [struct.unpack(">H", x[pal + 2*i:pal + 2*i + 2])[0] if pal + 2*i + 2 <= len(x) else 0 for i in range(256)]
    im = Image.new("RGBA", (w, h)); stride = (w + 1) // 2 if bpp == 4 else w
    for j in range(h):
        for i in range(w):
            o = at + j * stride + (i // 2 if bpp == 4 else i)
            if o >= len(x): return im
            v = x[o] if bpp == 8 else (x[o] >> 4 if i % 2 == 0 else x[o] & 15)
            p = c[v]; im.putpixel((i, j), ((p >> 11) * 8, (p >> 6 & 31) * 8, (p >> 1 & 31) * 8, 255 if p & 1 else 0))
    return im
if __name__ == "__main__":
    g, d, a, b = int(sys.argv[1]), int(sys.argv[2], 16), int(sys.argv[3], 16), int(sys.argv[4], 16)
    want = tuple(map(int, sys.argv[6].split("x"))) if len(sys.argv) > 6 else None
    rom = open(ROM[g], "rb").read(); got = []
    for f in range(a, b + 1):
        try: im = picture(mpfs.read(rom, mpfs.FS[g], d, f))
        except Exception: im = None
        if im and (not want or im.size == want): got.append((f, im))
    if not got: sys.exit("none")
    cw, ch = max(i.size[0] for _, i in got) + 6, max(i.size[1] for _, i in got) + 14; cols = max(1, 900 // cw)
    s = Image.new("RGB", (cols * cw, (len(got) + cols - 1) // cols * ch), (90, 90, 110)); dr = ImageDraw.Draw(s)
    for k, (f, i) in enumerate(got):
        x, y = k % cols * cw, k // cols * ch; s.paste(i, (x, y + 11), i); dr.text((x, y), "%X" % f, fill=(255, 255, 0))
    s.resize((s.size[0] * 2, s.size[1] * 2), 0).save(sys.argv[5]); print([hex(f) for f, _ in got])
