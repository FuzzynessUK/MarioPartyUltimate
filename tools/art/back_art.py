# back_art.py: the menus' moving background in pieces (src/src/game/ultimate_back.inl): each page's colours, the rays, a star
# and a ring. All drawn here. python tools/art/back_art.py
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
OUT = 'src/assets/ultimate/'
W, H = 1920, 1080
def field(w, h, cx, cy):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    return np.arctan2(yy - cy, xx - cx), np.hypot(xx - cx, yy - cy) / 1100
def smooth(col):
    return Image.fromarray(np.clip(col, 0, 255).astype("uint8"), "RGB")
def page(name, a, b):
    ang, r = field(W, H, W / 2, H * 0.42)
    t = np.clip(r, 0, 1)[..., None]
    base = np.array(a, np.float32) * (1 - t) + np.array(b, np.float32) * t
    light = 26 * np.exp(-(r[..., None] * 2.6) ** 2)
    smooth(base + light).save(OUT + 'back_' + name + '.png', optimize=True)
page('title', (72, 96, 232), (52, 20, 120))
page('minigames', (24, 176, 150), (6, 70, 96))
page('boards', (112, 92, 236), (44, 22, 112))
N = 1300 # half the size it is shown at
ang, r = field(N, N, N / 2, N / 2); r = r * 2
ray = np.clip((np.sin(ang * 14) * r * 45) + 0.5, 0, 1) * (0.16 + 0.10 * (1 - np.clip(r, 0, 1)))
im = np.zeros((N, N, 4), np.uint8); im[..., :3] = (190, 215, 255); im[..., 3] = (ray * 255).round()
Image.fromarray(im, 'RGBA').save(OUT + 'rays.png', optimize=True)
S = 96; Z = 4; M = S * Z
star = Image.new('L', (M, M)); R = M * 0.43
ImageDraw.Draw(star).polygon([(M / 2 + math.cos(math.radians(-90 + k * 36)) * (R if k % 2 == 0 else R * 0.52), M * 0.52 + math.sin(math.radians(-90 + k * 36)) * (R if k % 2 == 0 else R * 0.52)) for k in range(10)], fill=255)
star = star.filter(ImageFilter.GaussianBlur(M * 0.028)).point(lambda v: max(0, min(255, (v - 118) * 14)))
ring = Image.new('L', (M, M)); d = ImageDraw.Draw(ring)
d.ellipse([M * .06, M * .06, M * .94, M * .94], fill=255); d.ellipse([M * .24, M * .24, M * .76, M * .76], fill=70)
for name, m in (('star', star), ('ring', ring)):
    p = Image.new('RGBA', (S, S), (255, 255, 255, 0)); p.putalpha(m.resize((S, S), Image.LANCZOS)); p.save(OUT + 'shape_' + name + '.png', optimize=True)
