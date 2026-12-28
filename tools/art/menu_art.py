# menu_art.py: draws Mario Party Ultimate's own menu pictures (src/assets/ultimate): the logo and the pages' backgrounds.
# All drawn here from shapes and Luckiest Guy (Apache 2.0): no picture from the games. Needs pillow, numpy, shapely. python tools/art/menu_art.py FONTS
import sys, math, random
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
F = sys.argv[1]; OUT = 'src/assets/ultimate/'
S = 2
def font(n, size): return ImageFont.truetype(F + '/' + n, size)
LUCKY = 'apache_luckiestguy_LuckiestGuy-Regular.ttf'; TITAN = 'ofl_titanone_TitanOne-Regular.ttf'
def grow(mask, r):  # a mask made thicker by r pixels, round
    from PIL import Image
    big = mask.resize((mask.width // 2, mask.height // 2), Image.LANCZOS)
    k = max(1, r // 2)
    a = np.asarray(big, dtype=np.float32) / 255
    import math
    out = a.copy()
    for ang in range(0, 360, 10):
        for rr in (k, k * 0.55):
            dx, dy = round(math.cos(math.radians(ang)) * rr), round(math.sin(math.radians(ang)) * rr)
            out = np.maximum(out, np.roll(np.roll(a, dy, 0), dx, 1))
    im = Image.fromarray((out * 255).astype('uint8')).resize(mask.size, Image.LANCZOS)
    return im.filter(ImageFilter.GaussianBlur(max(2, r * 0.12))).point(lambda v: max(0, min(255, int((v - 96) * 4))))
def vgrad(size, stops):
    h = size[1]; ys = np.linspace(0, 1, h)
    cols = np.stack([np.interp(ys, [s[0] for s in stops], [s[1][c] for s in stops]) for c in range(3)], 1)
    return Image.fromarray(np.repeat(cols[:, None, :], size[0], 1).astype('uint8'), 'RGB')
def lighter(c, k): return tuple(int(v + (255 - v) * k) for v in c)
def darker(c, k): return tuple(int(v * (1 - k)) for v in c)
def star_points(cx, cy, r, inner=0.5, rot=-90):
    return [(cx + math.cos(math.radians(rot + i * 36)) * (r if i % 2 == 0 else r * inner), cy + math.sin(math.radians(rot + i * 36)) * (r if i % 2 == 0 else r * inner)) for i in range(10)]
def star(size, r, face=True):
    im = Image.new('RGBA', (size, size)); m = Image.new('L', (size, size)); c = size / 2
    ImageDraw.Draw(m).polygon(star_points(c, c + r * 0.05, r), fill=255)
    m = m.filter(ImageFilter.GaussianBlur(r * 0.07)).point(lambda v: 255 if v > 118 else max(0, (v - 100) * 14))
    im.paste(vgrad((size, size), [(0, (255, 250, 170)), (0.45, (255, 222, 40)), (1, (240, 150, 0))]), (0, 0), m)
    if face:
        d = ImageDraw.Draw(im)
        for s in (-1, 1):
            d.ellipse([c + s * r * 0.17 - r * 0.075, c - r * 0.17, c + s * r * 0.17 + r * 0.075, c + r * 0.2], fill=(25, 15, 40, 255))
            d.ellipse([c + s * r * 0.17 - r * 0.02, c - r * 0.13, c + s * r * 0.17 + r * 0.05, c - r * 0.01], fill=(255, 255, 255, 255))
    return im, m
def letter_line(text, colours, fnt, gap, arc, tilt, W, H, base_y):
    # each letter: its own mask (turned), place and colour
    fs = font(fnt[0], fnt[1]); widths = [fs.getlength(ch) if ch != ' ' else fnt[1] * 0.32 for ch in text]
    total = sum(widths) + gap * (len(text) - 1); x = (W - total) / 2; out = []
    k = 0
    for ch, w in zip(text, widths):
        if ch != ' ':
            t = (x + w / 2 - W / 2) / (total / 2)
            box = int(fnt[1] * 1.7); m = Image.new('L', (box, box))
            ImageDraw.Draw(m).text((box / 2, box / 2), ch, font=fs, fill=255, anchor='mm')
            m = m.rotate(-t * tilt + (4 if k % 2 else -4), Image.BICUBIC)
            full = Image.new('L', (W, H)); full.paste(m, (int(x + w / 2 - box / 2), int(base_y + arc * t * t - box / 2)))
            out.append((full, colours[k % len(colours)], ch)); k += 1
        x += w + gap
    return out
# The lettering of the N64 games' own titles, drawn anew: angular letters in red, green and blue, each a shape and its hole, on a
# height of about 35 units (y down).
RED, GRN, BLU, YEL = (232, 70, 40), (42, 178, 92), (134, 132, 214), (252, 226, 16)
M = [(12, 10.5), (17.5, 10.5), (20.3, 15), (23.5, 10.5), (28.7, 12), (37, 37.5), (28, 42), (28.5, 34), (24, 25.5), (19.5, 31.5), (16, 25.5), (15.2, 42.5), (4, 42.5)]
A1 = [(39, 12.5), (46, 13.5), (52, 33), (52, 42.5), (46, 42.5), (45.3, 38), (39, 36), (34.5, 20.5)], [(42, 22.5), (44, 29.6), (39.2, 29.6)]
R1 = [(55.5, 10.5), (66, 10.5), (75.6, 16), (75.6, 25.5), (69, 29), (77, 38), (72, 42.3), (63, 31), (62.8, 40), (55, 40)], [(63.2, 18.8), (67.3, 22), (63.2, 24.5)]
I1 = [(80.5, 10.5), (87.3, 10.5), (86.8, 35), (88, 37), (88, 42.5), (78, 42.5), (80.5, 38), (78.5, 34)]
O1 = [(96.5, 17), (106, 17), (112.6, 24), (111, 38), (98, 42.5), (89.5, 35), (90, 22.5)], [(101.5, 26), (105, 28.8), (103.7, 33), (99.5, 33), (98, 28.8)]
P1 = [(118, 10.5), (127.5, 10.5), (138.4, 15.5), (138.4, 25.8), (131.5, 32.3), (127, 32.8), (126.8, 42.5), (118.3, 42.5)], [(127, 19.8), (131.3, 19.8), (127, 26)]
A2 = [(145.5, 12.5), (151, 13.5), (156.8, 26), (157, 42.5), (153, 42.5), (152.6, 38.3), (144.2, 35.5), (141, 39.8), (132.8, 36.3), (141, 26.5), (141, 20.5)], [(148.2, 22.8), (151, 29.6), (145.8, 29.6)]
R2 = [(159, 10.5), (169.5, 10.8), (174, 13.5), (174.2, 23), (180, 23.8), (180, 25.7), (173, 29.6), (181.7, 37.5), (177.2, 42.3), (168, 31), (167.7, 40), (160, 40)], [(167, 19), (171.6, 22.3), (167, 24.6)]
T2 = [(177, 13.8), (199, 13.3), (195.8, 17), (198, 22), (194.5, 22.8), (195, 42.5), (185, 42.5), (187.3, 21), (177, 21)]
Y2 = [(204.5, 12.7), (211.5, 19.8), (218.3, 10.2), (225.8, 17.3), (214.2, 29.8), (216.4, 42.5), (206.8, 42.5), (206, 29.8), (198.6, 18)]
# ULTIMATE is small, so its letters are plain and even: one stroke width, straight feet, no notches (x from 0).
U3 = [(0, 10), (9.5, 10), (9.5, 30.5), (12, 33.5), (15, 33.5), (17.5, 30.5), (17.5, 10), (27, 10), (27, 35), (20, 43), (7, 43), (0, 35)]
L3 = [(0, 10), (9.5, 10), (9.5, 34), (21, 34), (21, 43), (0, 43)]
T3 = [(0, 10), (26, 10), (26, 19), (17.8, 19), (17.8, 43), (8.2, 43), (8.2, 19), (0, 19)]
I3 = [(0, 10), (10, 10), (10, 43), (0, 43)]
M3 = [(0, 43), (2, 10), (11.5, 10), (18, 23.5), (24.5, 10), (34, 10), (36, 43), (26.5, 43), (25.7, 28), (20.4, 38), (15.6, 38), (10.3, 28), (9.5, 43)]
A3 = [(0, 43), (9.5, 10), (20.5, 10), (30, 43), (20, 43), (18.7, 37.5), (11.3, 37.5), (10, 43)], [(15, 20.5), (17.2, 30), (12.8, 30)]
E3 = [(0, 10), (21, 10), (21, 18.5), (9.5, 18.5), (9.5, 22.3), (19, 22.3), (19, 30.3), (9.5, 30.3), (9.5, 34.5), (21, 34.5), (21, 43), (0, 43)]
def draw_logo():
    from shapely.geometry import Polygon
    from shapely.ops import unary_union
    from shapely import affinity
    W, H = 1640 * S, 1080 * S; im = Image.new('RGBA', (W, H)); rnd = random.Random(4)
    def shape(g): return Polygon(g[0], [g[1]]) if isinstance(g, tuple) else Polygon(g)
    def mask(g):
        m = Image.new('L', (W, H)); d = ImageDraw.Draw(m)
        for q in getattr(g, 'geoms', [g]):
            if q.is_empty: continue
            d.polygon(list(q.exterior.coords), fill=255)
            for i in q.interiors: d.polygon(list(i.coords), fill=0)
        return m
    def fat(g, r): return g.buffer(r, join_style=2, mitre_limit=2.2)
    def fill(col, m): im.paste(col + (255,), (0, 0), m)
    def line(letters, k, x0, y0, arc=0.0): # placed: k pixels a unit from (x0, y0); [(shape, colour, turn)]
        out = []
        for g, col, turn, dx, dy in letters:
            g = affinity.translate(shape(g), dx, dy); g = affinity.rotate(g, turn, origin='center')
            out.append((affinity.affine_transform(g, [k * S, 0, 0, k * S, x0 * S, y0 * S]), col))
        return out
    K = 9.6
    top = line([(M, RED, 0, 0, 0), (A1, GRN, 0, 0, 0), (R1, BLU, 0, 0, 0), (I1, RED, 0, 0, 0), (O1, GRN, 0, 0, 0)], K, 820 - 58 * K, -25)
    mid = line([(P1, RED, 0, 0, 0), (A2, BLU, 0, 0, 0), (R2, GRN, 0, 0, 0), (T2, BLU, 0, 0, 0), (Y2, RED, 0, 0, 0)], K, 820 - 171.5 * K, 318)
    # each letter with its own size, turn, lean and flare (wider at the top or the feet), up or down a little; whole strokes
    def lively(g, size, turn, lean, flare, down):
        f = lambda x, y: ((x - mid_x) * (1 + flare * (y - 26.5) / 16.5) + lean * (26.5 - y), (y - 26.5))
        q = shape(g); mid_x = (q.bounds[0] + q.bounds[2]) / 2
        q = affinity.rotate(Polygon([f(*c) for c in q.exterior.coords], [[f(*c) for c in i.coords] for i in q.interiors]), turn, origin=(0, 0))
        return affinity.translate(affinity.scale(q, size, size, origin=(0, 0)), 0, down)
    word, x = [], 0.0
    for g, size, turn, lean, flare, down, after in (
        (U3, 1.10, -5, 0.00, -0.10, -0.5, 1.5), (L3, 0.98, 4, 0.05, 0.10, 1.5, 1.0), (T3, 1.08, -4, 0.00, -0.08, -1.5, 0.5), (I3, 1.00, 6, 0.00, 0.16, 1.5, 3.0),
        (M3, 1.12, -3, 0.00, -0.08, -0.5, -4.0), (A3, 1.08, 4, 0.00, -0.16, 0.8, -4.0), (T3, 1.06, 5, 0.00, -0.10, -1.8, -5.0), (E3, 1.12, -5, 0.04, -0.06, 0.2, 0)):
        q = lively(g, size, turn, lean, flare, down); x0 = q.bounds[0]
        if word: # as near the last letter as their outlines let it, whatever their angles
            q = affinity.translate(q, word[-1].bounds[2] - x0 + 9, 0)
            while q.distance(word[-1]) > 4.6 + after * 0.35: q = affinity.translate(q, -0.25, 0)
        if g is E3: q = affinity.translate(q, -6.5, 0) # (the E stands a little in front of the T)
        word.append(q)
    x0, x1 = word[0].bounds[0], word[-1].bounds[2]; k3 = 1240 / (x1 - x0)
    low = [(affinity.affine_transform(q, [k3 * S, 0, 0, k3 * S, (820 - (x0 + x1) / 2 * k3) * S, 856 * S]), c) for q, c in zip(word, (RED, BLU, GRN, RED, BLU, GRN, RED, BLU))]
    big, all3 = top + mid, top + mid + low
    navy = lambda L, r: unary_union([fat(g, r * S) for g, _ in L])
    rim, rim3 = navy(big, 25), navy(low, 25)
    from shapely.geometry import box # (between the T and the E: the outline's colour, not the sides')
    t, e = low[-2][0], low[-1][0]; rim3 = rim3.union(t.union(e).convex_hull.intersection(box(t.centroid.x, 0, e.centroid.x, H)).buffer(12 * S, join_style=2))
    def sweep(g, down): return unary_union([affinity.translate(g, 0, d * S) for d in range(0, down + 1, 2)])
    rim = unary_union([Polygon(q.exterior, [i for i in q.interiors if Polygon(i).area > (22 * S) ** 2]) for q in getattr(rim, 'geoms', [rim])]) # (no specks)
    deep, deep3 = sweep(rim, 36), sweep(rim3, 28)
    def whole(g, r): # its small gaps and holes closed
        g = g.buffer(r, join_style=2).buffer(-r, join_style=2)
        return unary_union([Polygon(q.exterior) for q in getattr(g, 'geoms', [g])])
    deep = whole(deep, 26 * S); deep3 = whole(deep3, 16 * S)
    # what shows between the letters is the outline's navy; white is only a thin line around the whole
    solid = lambda g: unary_union([Polygon(q.exterior) for q in getattr(g, 'geoms', [g])])
    behind = solid(unary_union([deep, deep3]).buffer(16 * S, join_style=2, mitre_limit=2).buffer(-16 * S, join_style=2, mitre_limit=2).union(unary_union([deep, deep3])))
    white = solid(fat(behind, 7 * S))
    sh = ImageChops.offset(mask(white), 0, 14 * S).filter(ImageFilter.GaussianBlur(12 * S)).point(lambda v: int(v * 0.55))
    im.paste((5, 0, 25, 255), (0, 0), sh)
    fill((255, 255, 255), mask(white))
    fill((46, 18, 98), mask(behind))
    for body, edges, down in ((deep, rim, 7), (deep3, rim3, 6)): # the sides, corrugated gold, a lit lip under the navy
        im.paste(vgrad((W, H), [(0, (246, 178, 30)), (1, (226, 146, 20))]).convert('RGBA'), (0, 0), mask(body))
        edge = np.zeros((H, W), np.float32); edge[:] = np.where(np.arange(W) % (11 * S) < 3 * S, 110, 0)
        im.paste((120, 60, 0, 255), (0, 0), ImageChops.multiply(Image.fromarray(edge.astype('uint8')).filter(ImageFilter.GaussianBlur(S)), mask(body)))
        lip = affinity.translate(edges, 0, down * S); im.paste((255, 214, 70, 255), (0, 0), ImageChops.multiply(mask(lip), mask(body)).point(lambda v: v * 3 // 4))
        fill((48, 18, 98), mask(edges))
    for n, (g, col) in enumerate(all3):
        if n == len(all3) - 1: fill((48, 18, 98), mask(navy([(g, col)], 19)))
        m = mask(g); bb = m.getbbox(); w, h = bb[2] - bb[0], bb[3] - bb[1]
        # ridged cardboard, as the games' lettering is cut from: even ridges, lit on one side and dark in between, a little worn
        ang = math.radians((58, -32, 26, 88, -32, 52, -36, 20, -40, 74, 64, -30, 24, 84, -34, 50, -28, 28)[n % 18]); step = (25 if n < 10 else 17) * S
        yy, xx = np.mgrid[0:h, 0:w].astype(np.float32); grain = np.random.default_rng(n)
        def cloud(size, amount): # soft noise
            g = Image.fromarray(grain.integers(0, 255, (h // size + 2, w // size + 2)).astype('uint8')).resize((w, h), Image.BICUBIC)
            return (np.asarray(g, np.float32) / 127.5 - 1) * amount
        t = (-xx * math.sin(ang) + yy * math.cos(ang) + cloud(16 * S, 1.3 * S)) / step; q = t - np.floor(t)
        ridge = 0.10 * np.sin(q * 2 * math.pi) - 0.34 * np.exp(-((q - 0.86) / 0.085) ** 2) + 0.16 * np.exp(-((q - 0.22) / 0.12) ** 2)
        k = (ridge * (1 + cloud(9 * S, 0.45)) + cloud(2 * S, 0.055) + cloud(30 * S, 0.05) + 0.05 - 0.10 * (yy / h))[..., None]
        flat = np.array(col, np.float32) * np.ones((h, w, 1), np.float32)
        v = np.concatenate([np.where(k < 0, flat * (1 + k), flat + (255 - flat) * k), np.full((h, w, 1), 255, np.float32)], 2)
        im.paste(Image.fromarray(v.clip(0, 255).astype('uint8'), 'RGBA'), bb[:2], m.crop(bb))
    # stars at the corners
    for cx, cy, r, rot in ((148, 215, 80, 18), (1492, 200, 90, -16), (170, 560, 50, -14), (1478, 590, 56, 20)):
        st, sm = star(int(r * 3 * S), r * S); st = st.rotate(rot, Image.BICUBIC); sm = sm.rotate(rot, Image.BICUBIC)
        at = (int(cx * S - r * 1.5 * S), int(cy * S - r * 1.5 * S))
        im.paste((255, 255, 255, 255), at, grow(sm, 13 * S)); im.paste((24, 14, 84, 255), at, grow(sm, 9 * S)); im.paste(st, at, st)
    im = im.resize((W // S, H // S), Image.LANCZOS)
    im.crop(im.getbbox()).save(OUT + 'logo.png', optimize=True)
    print('logo', im.getbbox())
def dice_block(size, numbers, rot, al):
    # a dice block of the games: white, rounded, a coloured number on each side; seen from a corner, turned by rot
    N = 200; Z = 3; R = size * Z; cols = [(226, 40, 60), (44, 74, 220), (130, 40, 190), (20, 150, 80), (236, 120, 10)]
    q = math.radians(rot); im = Image.new('RGBA', (int(R * 2.4),) * 2); mid = R * 1.2
    def at(x, y): return (mid + (x * math.cos(q) - y * math.sin(q)) * R, mid + (x * math.sin(q) + y * math.cos(q)) * R)
    a, b = 0.80, 0.42 # half the width, and the top side's half height
    p = {'l': (-a, -0.40), 'c': (0, -0.40 + b), 'r': (a, -0.40), 't': (0, -0.40 - b), 'dl': (-a, 0.46), 'dc': (0, 0.46 + b), 'dr': (a, 0.46)}
    hull = Image.new('L', im.size); ImageDraw.Draw(hull).polygon([at(*p[k]) for k in ('t', 'r', 'dr', 'dc', 'dl', 'l')], fill=255)
    hull = hull.filter(ImageFilter.GaussianBlur(R * 0.05)).point(lambda v: max(0, min(255, (v - 118) * 12)))
    im.paste((110, 104, 170, 255), (0, 0), hull)
    for k, (quad, shade) in enumerate(((('l', 'c', 'dc', 'dl'), 236), (('c', 'r', 'dr', 'dc'), 204), (('l', 't', 'r', 'c'), 255))):
        face = Image.new('RGBA', (N, N)); d = ImageDraw.Draw(face); d.rounded_rectangle([5, 5, N - 6, N - 6], 34, fill=(shade, shade, min(255, shade + 8), 255))
        n = numbers[k]; d.text((N / 2, N / 2 + 6), str(n), font=font(LUCKY, 150 if n < 10 else 118), fill=darker(cols[n % 5], 0 if shade > 210 else 0.15) + (255,), anchor='mm')
        P = [at(*p[c]) for c in quad]; m = []; v = []
        for (x, y), (u, w) in zip(P, ((0, 0), (N, 0), (N, N), (0, N))):
            m += [[x, y, 1, 0, 0, 0, -u * x, -u * y], [0, 0, 0, x, y, 1, -w * x, -w * y]]; v += [u, w]
        im.alpha_composite(face.transform(im.size, Image.PERSPECTIVE, list(np.linalg.solve(np.array(m), np.array(v))), Image.BICUBIC))
    im = im.resize((im.width // Z,) * 2, Image.LANCZOS); im.putalpha(im.getchannel('A').point(lambda v: int(v * al))); return im
def background(name, a, b, c, seed, rays=1.0):
    # a sunburst of two shades from a little above the middle, light in the centre, stars and dice floating over it
    W, H = 1920, 1080; yy, xx = np.mgrid[0:H, 0:W].astype(np.float32); cx, cy = W / 2, H * 0.42
    ang = np.arctan2(yy - cy, xx - cx); r = np.hypot(xx - cx, (yy - cy)) / 1100
    ray = np.clip((np.sin(ang * 14) * r * 90) + 0.5, 0, 1)[..., None]
    t = np.clip(r, 0, 1)[..., None]
    base = np.array(a, np.float32) * (1 - t) + np.array(b, np.float32) * t
    col = base + (np.array(c, np.float32) - base) * ray * (0.20 + 0.12 * (1 - t)) * rays
    col += 26 * np.exp(-(r[..., None] * 2.6) ** 2)
    im = Image.fromarray(np.clip(col, 0, 255).astype('uint8'), 'RGB').convert('RGBA')
    rnd = random.Random(seed); lay = Image.new('RGBA', (W, H))
    spots = [(gx * W / 8 + rnd.uniform(-70, 70), gy * H / 5 + rnd.uniform(-50, 50)) for gx in range(9) for gy in range(6)]
    for i, (x, y) in enumerate(spots):
        away = abs(x - W / 2) / (W / 2)
        al = int(18 + 34 * away); size = rnd.randint(34, 78); rot = rnd.uniform(-35, 35); k = (i // 6 + i % 6) % 3
        if k == 0: continue # (MP3's own dice float there, from the player's ROM: ultimate_ui.cpp, put_dice)
        elif k == 1:
            _, m = star(size * 3, int(size * 0.8), False); m = m.rotate(rot, Image.BICUBIC); p = Image.new('RGBA', m.size, (255, 255, 255, 0)); p.putalpha(m.point(lambda v: v * al // 255))
        else:
            p = Image.new('RGBA', (size * 2, size * 2)); d = ImageDraw.Draw(p); d.ellipse([size * .45, size * .45, size * 1.55, size * 1.55], fill=(255, 255, 255, al)); d.ellipse([size * .68, size * .68, size * 1.32, size * 1.32], fill=(255, 255, 255, al // 3))
        lay.alpha_composite(p, (max(0, int(x)), max(0, int(y)))) if x < W and y < H else None
    im.alpha_composite(lay)
    im.convert('RGB').save(OUT + name + '.png', optimize=True)
draw_logo()
background('back_title', (72, 96, 232), (52, 20, 120), (120, 150, 255), 3)
background('back_minigames', (24, 176, 150), (6, 70, 96), (120, 240, 190), 8)
background('back_boards', (112, 92, 236), (44, 22, 112), (160, 150, 255), 11, 0.35)
