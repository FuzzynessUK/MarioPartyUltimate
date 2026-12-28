# The Controls page's N64 controller (src/assets/ultimate/controller.png): Evan-Amos's photograph, in the public domain
# (commons.wikimedia.org/wiki/File:Nintendo-64-Controller-Gray-Flat.jpg), cut out of its white, without the cable.
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
im = Image.open('tools/art/src/Nintendo-64-Controller-Gray-Flat.jpg').convert('RGB'); k = im.width / 900 # (measured at 900 wide)
light = im.convert('L').point(lambda v: 255 if v > 243 else 0)
for p in ((0, 0), (im.width - 1, 0), (0, im.height - 1), (im.width - 1, im.height - 1), (int(200 * k), im.height - 1), (int(700 * k), 0)): 
    if light.getpixel(p) == 255: ImageDraw.floodfill(light, p, 128)
a = np.array(light) != 128
grey = np.array(im.convert('L')); y = np.arange(im.height)[:, None]
a &= ~((y < 46 * k) & (grey < 120)) & (y > 37 * k) # the cable
m = Image.fromarray((a * 255).astype('uint8')).filter(ImageFilter.MedianFilter(9)).filter(ImageFilter.MinFilter(9)).filter(ImageFilter.GaussianBlur(3))
im.putalpha(m)
im = im.crop([int(v * k) for v in (10, 30, 890, 882)]).resize((1200, 1162), Image.LANCZOS)


# The page's picture: a flat drawing over that outline.
S = 2; W, H = 1200, 1162
body = im.getchannel('A').resize((W * S, H * S), Image.LANCZOS).filter(ImageFilter.GaussianBlur(9)).point(lambda v: 255 if v > 127 else 0)
INK, GREY, DARK, MID = (70, 70, 74), (190, 191, 193), (84, 87, 91), (160, 158, 162)
o = Image.new('RGBA', (W * S, H * S)); o.paste(GREY + (255,), (0, 0), body); d = ImageDraw.Draw(o)
def pts(p): return [(x * S, y * S) for x, y in p]
def curve(p, n=24): # through the points
    q = [p[0]] + list(p) + [p[-1]]; r = []
    for i in range(1, len(q) - 2):
        for t in np.linspace(0, 1, n, endpoint=False):
            r.append(tuple(0.5 * (2 * q[i][j] + (q[i + 1][j] - q[i - 1][j]) * t + (2 * q[i - 1][j] - 5 * q[i][j] + 4 * q[i + 1][j] - q[i + 2][j]) * t * t + (3 * q[i][j] - q[i - 1][j] - 3 * q[i + 1][j] + q[i + 2][j]) * t ** 3) for j in (0, 1)))
    return r + [p[-1]]
def line(p, w=5): d.line(pts(p), fill=INK, width=w * S, joint='curve')
for side in (False, True):
    f = (lambda p: [(1202 - x, y) for x, y in p]) if side else (lambda p: p)
    d.polygon(pts(f([(112, 176), (118, 150), (200, 112), (372, 86), (366, 114), (230, 136), (150, 166)])), fill=DARK); line(curve(f([(112, 178), (150, 162), (230, 134), (368, 112)])), 3)
    d.polygon(pts(f([(384, 56), (372, 100), (410, 316)])), fill=MID); line(f([(384, 56), (410, 316)]), 3)
    line(curve(f([(44, 380), (66, 446), (120, 508), (190, 542), (262, 566)])), 5)
def disc(x, y, r, c, w=4): d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=c, outline=INK, width=w * S)
disc(240, 357, 122, MID, 3)
a, b = 98, 36
d.polygon(pts([(240 + x, 357 + y) for x, y in ((-b, -a), (b, -a), (b, -b), (a, -b), (a, b), (b, b), (b, a), (-b, a), (-b, b), (-a, b), (-a, -b), (-b, -b))]), fill=DARK)
for x, y in ((0, -1), (1, 0), (0, 1), (-1, 0)):
    d.polygon(pts([(240 + x * 80, 357 + y * 80), (240 + x * 54 + y * 17, 357 + y * 54 + x * 17), (240 + x * 54 - y * 17, 357 + y * 54 - x * 17)]), fill=MID)
disc(998, 314, 92, MID, 3)
disc(606, 624, 124, (108, 113, 119)); disc(606, 624, 62, (226, 229, 238))
font = lambda n: ImageFont.truetype('tmp/fonts/apache_luckiestguy_LuckiestGuy-Regular.ttf', n * S)
from PIL import ImageFont
for x, y, r, c, t, n in ((607, 390, 46, (240, 62, 36), 'START', 24), (828, 383, 47, (18, 200, 122), 'B', 52), (912, 465, 47, (30, 78, 222), 'A', 52),
        (998, 248, 36, (255, 220, 30), '', 0), (1000, 379, 36, (255, 220, 30), '', 0), (929, 314, 36, (255, 220, 30), '', 0), (1066, 314, 36, (255, 220, 30), '', 0)):
    disc(x, y, r, c)
    if t: d.text((x * S, (y + (2 if n < 30 else 4)) * S), t, font=font(n), fill='white' if n < 30 else tuple(int(v * 0.62) for v in c), anchor='mm')
for x, y, u, v in ((998, 248, 0, -1), (1000, 379, 0, 1), (929, 314, -1, 0), (1066, 314, 1, 0)):
    d.polygon(pts([(x + u * 19, y + v * 19), (x - u * 10 + v * 17, y - v * 10 + u * 17), (x - u * 10 - v * 17, y - v * 10 - u * 17)]), fill=(150, 118, 0))
d.rounded_rectangle([288 * S, 630 * S, 382 * S, 760 * S], 26 * S, fill=GREY, outline=INK, width=5 * S)
d.text((335 * S, 700 * S), 'Z', font=font(74), fill=DARK, anchor='mm')
for x, t in ((228, 'L'), (974, 'R')): d.text((x * S, 168 * S), t, font=font(44), fill=DARK, anchor='mm')
keep = body.copy(); ImageDraw.Draw(keep).rounded_rectangle([288 * S, 630 * S, 382 * S, 760 * S], 26 * S, fill=255); o.putalpha(keep)
edge = np.array(body.filter(ImageFilter.MaxFilter(3))) # its outline
e = Image.fromarray(edge).filter(ImageFilter.GaussianBlur(5)); e = np.abs(np.array(e).astype(int) - 128) < 100
o.paste(INK + (255,), (0, 0), Image.fromarray((e * 255).astype('uint8')))
o.resize((W, H), Image.LANCZOS).save('src/assets/ultimate/controller.png', optimize=True)
