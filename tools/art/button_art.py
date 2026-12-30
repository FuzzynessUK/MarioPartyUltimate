# button_art.py: draws the main menu's buttons (src/assets/ultimate/b_<name>.png, and _on: the one looked at).
# All drawn here from shapes and Lilita One (OFL, src/assets): no picture from the games. Needs pillow, numpy, shapely.
# python tools/art/button_art.py
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
from shapely.geometry import Polygon, Point, LineString, box, MultiPolygon
from shapely.ops import unary_union
from shapely import affinity
OUT = 'src/assets/ultimate/'
FONT = 'src/assets/LilitaOne-Regular.ttf'
S = 4      # drawn at 4 pixels a dp, kept at 2
PAD = 12   # room round the frame for the light and the shadow, dp

# --- shapes, each about 100 across, round (0, 0), y down ---
def rnd(g, r): return g.buffer(-r).buffer(r).buffer(r).buffer(-r)
def poly(*p): return Polygon(p)
def star(r=50, inner=0.52): return rnd(Polygon([(math.sin(i * math.pi / 5) * (r if i % 2 == 0 else r * inner), -math.cos(i * math.pi / 5) * (r if i % 2 == 0 else r * inner)) for i in range(10)]), 3.5)
def disc(r, x=0, y=0): return Point(x, y).buffer(r, 48)
def bar(x0, y0, x1, y1, w): return LineString([(x0, y0), (x1, y1)]).buffer(w / 2, 24)
def rr(x0, y0, x1, y1, r): return box(x0 + r, y0 + r, x1 - r, y1 - r).buffer(r, 24)
def bang(): return unary_union([Polygon([(-9, -34), (9, -34), (6, 10), (-6, 10)]).buffer(3), disc(8.5, 0, 26)])
def ask():
    arc = LineString([(math.cos(math.radians(a)) * 16, math.sin(math.radians(a)) * 16 - 15) for a in range(-185, 62, 6)] + [(0, 6), (0, 11)]).buffer(6.5, 16)
    return unary_union([arc, disc(8, 0, 29)])
def ring(inside, r=50, w=7): return unary_union([disc(r).difference(disc(r - w)), disc(r - w - 5).difference(inside)])
def note(): return unary_union([affinity.rotate(affinity.scale(disc(1), 14, 11), -18).buffer(0.1), ]) and unary_union([
    affinity.translate(affinity.rotate(affinity.scale(disc(1), 14, 10.5), -18), -20, 28), affinity.translate(affinity.rotate(affinity.scale(disc(1), 14, 10.5), -18), 24, 20),
    box(-13, -34, -6, 28), box(31, -42, 38, 20), poly((-13, -34), (38, -42), (38, -26), (-13, -18))])
def rocket():
    body = Polygon([(math.sin(t) * 19 * (1 if y < 0 else 1), 0) for t, y in ()] + [(0, -58), (11, -44), (18, -26), (20, -6), (17, 16), (11, 30), (-11, 30), (-17, 16), (-20, -6), (-18, -26), (-11, -44)])
    fins = [poly((18, 4), (34, 22), (34, 42), (13, 28)), poly((-18, 4), (-34, 22), (-34, 42), (-13, 28))]
    fire = poly((-9, 35), (9, 35), (5, 46), (0, 60), (-5, 46))
    return unary_union([rnd(body.buffer(1), 4).difference(disc(9, 0, -16)).difference(LineString([(-30, 6), (30, 6)]).buffer(2)), rnd(fire, 2)] + [rnd(f, 2) for f in fins])
def piece():
    g = rr(-30, -30, 30, 30, 4)
    g = unary_union([g, disc(12, 0, -39), disc(12, 39, 0), box(-6, -34, 6, -26), box(26, -6, 34, 6)])
    return rnd(g.difference(disc(12, 0, 22)).difference(disc(12, -22, 0)), 2)
def bomb():
    return unary_union([disc(33, 0, 10).difference(affinity.rotate(affinity.scale(disc(1), 9, 5), -40, origin=(0, 0)).buffer(0) if False else affinity.translate(affinity.rotate(affinity.scale(disc(1), 10, 5), -42), -14, -6)),
        rr(-10, -36, 10, -24, 3), LineString([(0, -36), (4, -46), (14, -50), (24, -46)]).buffer(3), affinity.translate(affinity.scale(star(14), 1, 1), 32, -44)])
def flag(): return unary_union([box(-32, -48, -24, 50), disc(7, -28, -50), rnd(poly((-22, -42), (6, -36), (38, -44), (38, 4), (6, 12), (-22, 4)), 2).difference(affinity.scale(star(17), 1, 1).buffer(0) if False else affinity.translate(star(17), 8, -17))])
def globe():
    g = disc(46); cuts = [LineString([(-60, 0), (60, 0)]).buffer(2.6), LineString([(0, -60), (0, 60)]).buffer(2.6)]
    e = affinity.scale(disc(1), 22, 46); cuts.append(e.buffer(2.6).difference(e.buffer(-2.6)))
    for s in (-1, 1): cuts.append(LineString([(math.sin(t) * 60, s * 24 + s * (-6) * math.cos(t)) for t in np.linspace(-1.5, 1.5, 20)]).buffer(2.6))
    return g.difference(unary_union(cuts))
def waves():
    out = [disc(9, 0, 30)]
    for r in (28, 48, 68): out.append(LineString([(math.sin(t) * r, 30 - math.cos(t) * r) for t in np.linspace(-0.8, 0.8, 24)]).buffer(6, 16))
    return affinity.translate(unary_union(out), 0, -2)
def bubble():
    return unary_union([rr(-44, -34, 44, 22, 14), poly((-24, 16), (0, 16), (-26, 42))]).difference(unary_union([disc(6, x, -6) for x in (-20, 0, 20)]))
def gear(n=8):
    teeth = [affinity.rotate(rnd(poly((-10, -49), (10, -49), (14, -30), (-14, -30)), 2), k * 360 / n, origin=(0, 0)) for k in range(n)]
    return rnd(unary_union([disc(37)] + teeth), 1.5).difference(disc(15))
def sliders():
    out = []
    for y, x in ((-28, 14), (0, -16), (28, 20)):
        out += [LineString([(-42, y), (42, y)]).buffer(4).difference(disc(16, x, y)), disc(11.5, x, y)]
    return unary_union(out)
def disk():
    g = poly((-42, -42), (28, -42), (42, -28), (42, 42), (-42, 42)); g = rnd(g.buffer(2), 5)
    return g.difference(rr(-22, -46, 18, -16, 2)).union(box(4, -40, 12, -22)).difference(rr(-28, 2, 28, 36, 3)).union(unary_union([box(-20, 10, 20, 15), box(-20, 22, 20, 27)]))
def wrench():
    g = unary_union([bar(-22, 22, 24, -24, 17), disc(23, 28, -28), disc(17, -27, 27)])
    return rnd(g.difference(affinity.rotate(box(28 - 9, -28 - 40, 28 + 9, -28 + 3), 45, origin=(28, -28))).difference(disc(6.5, -27, 27)), 1.5)
def download(): # an arrow down into a tray
    arrow = unary_union([box(-9, -46, 9, -8), poly((-27, -12), (27, -12), (0, 18))]); tray = box(-42, 8, 42, 42).difference(box(-28, 0, 28, 28))
    return unary_union([rnd(arrow, 2), rnd(tray, 2)])
def code(): # </>
    return unary_union([LineString([(-28, -20), (-48, 0), (-28, 20)]).buffer(6), LineString([(28, -20), (48, 0), (28, 20)]).buffer(6), bar(9, -28, -9, 28, 11)])
def moon(): return rnd(disc(46).difference(disc(40, 22, -14)), 1.5)
def pipe(): # a warp pipe
    return unary_union([rnd(box(-50, -44, 50, -12), 4).difference(box(-38, -40, -30, -16)), rnd(box(-40, -8, 40, 60), 1).difference(box(-28, -8, -20, 60))])
def cross(): return unary_union([bar(-34, -34, 34, 34, 24), bar(-34, 34, 34, -34, 24)])
def open_door(): # a door standing open, seen from the front
    frame = box(-36, -52, 36, 52).difference(box(-27, -43, 27, 52)); leaf = poly((-23, -39), (12, -28), (12, 60), (-23, 48)).difference(disc(4, 4, 14))
    return unary_union([rnd(frame, 0.5), rnd(leaf, 0.8)])
def way_out(): # the same, made to be seen behind words: a wide doorway and an arrow with a tall head
    frame = unary_union([box(-62, -50, 2, -38), box(-62, 38, 2, 50), box(-62, -50, -50, 50), box(-10, -50, 2, -30), box(-10, 30, 2, 50)])
    return unary_union([rnd(frame, 1), rnd(unary_union([box(-30, -11, 24, 11), poly((18, -42), (64, 0), (18, 42))]), 2.5)])
def door():
    frame = unary_union([box(-40, -46, 8, -36), box(-40, 36, 8, 46), box(-40, -46, -30, 46), box(-2, -46, 8, -22), box(-2, 22, 8, 46)])
    arrow = unary_union([box(-14, -8, 28, 8), poly((22, -24), (50, 0), (22, 24))])
    return unary_union([rnd(frame, 1), rnd(arrow, 2)])
def power(): return unary_union([bar(0, -44, 0, -4, 11), LineString([(math.sin(t) * 34, -math.cos(t) * 34 + 4) for t in np.linspace(0.62, 5.66, 60)]).buffer(5.5, 16)])
def coin(): return ring(affinity.scale(star(26), 1, 1), 46, 8)
def pad():
    g = unary_union([rr(-50, -24, 50, 16, 20), affinity.rotate(rr(-52, -10, -26, 38, 12), 14), affinity.rotate(rr(26, -10, 52, 38, 12), -14)])
    cut = [box(-35, -9, -17, -3), box(-29, -15, -23, 3), disc(4.5, 24, -10), disc(4.5, 33, -2), disc(4.5, 15, -2), disc(4.5, 24, 6)]
    return g.difference(unary_union(cut))
def arrow_up(): return None
def digit(n): # a number of the menu's font, on a face from 0 to 1
    f = ImageFont.truetype(FONT, 200); m = Image.new('L', (400, 300)); ImageDraw.Draw(m).text((200, 150), str(n), font=f, fill=255, anchor='mm')
    a = np.asarray(m) > 127; runs = []
    for y in range(300):
        e = np.flatnonzero(np.diff(np.concatenate([[0], a[y].astype(int), [0]])))
        runs += [box(x0, y - 0.05, x1, y + 1.05) for x0, x1 in zip(e[::2], e[1::2])]
    g = unary_union(runs).buffer(1.5).buffer(-1.5).simplify(0.6); x0, y0, x1, y1 = g.bounds; k = min(0.62 / (y1 - y0), 0.74 / (x1 - x0))
    return affinity.affine_transform(g, [k, 0, 0, k, 0.5 - k * (x0 + x1) / 2, 0.5 - k * (y0 + y1) / 2])
def cube(a, b, c): # Mario Party's dice block, a corner of it to the front: its top, left and right side, the numbers cut out
    r = 50; p = [(math.sin(math.radians(k * 60)) * r, -math.cos(math.radians(k * 60)) * r) for k in range(6)]; out = []
    for q, n in zip(([p[5], p[0], (0, 0)], [p[5], (0, 0), p[4]], [(0, 0), p[1], p[3]]), (a, b, c)):
        o = np.array(q[0]); u = np.array(q[1]) - o; v = np.array(q[2]) - o
        out.append(rnd(Polygon([tuple(o), tuple(o + u), tuple(o + u + v), tuple(o + v)]).buffer(-1.8), 6).difference(affinity.affine_transform(digit(n), [u[0], v[0], u[1], v[1], o[0], o[1]])))
    return unary_union(out)
def boo():
    e = lambda x, y, a, b, t=0: affinity.translate(affinity.rotate(affinity.scale(disc(1), a, b), t), x, y)
    body = rnd(unary_union([e(0, 0, 40, 38), e(-41, 6, 13, 9, 30), e(41, 6, 13, 9, -30), Polygon([(8, 34), (34, 20), (44, 44), (30, 40)])]), 3)
    grin = Polygon([(-20, 10), (20, 10), (15, 22), (6, 27), (-6, 27), (-15, 22)]).buffer(2)
    teeth = unary_union([Polygon([(x - 5, 7), (x + 5, 7), (x, 17)]) for x in (-11, 11)])
    return body.difference(unary_union([e(-10, -8, 4.2, 10), e(10, -8, 4.2, 10), LineString([(-22, -24), (-7, -20)]).buffer(2.4), LineString([(22, -24), (7, -20)]).buffer(2.4), grin.difference(teeth)]))
def crown():
    g = poly((-44, 28), (-50, -20), (-24, 2), (0, -36), (24, 2), (50, -20), (44, 28))
    return unary_union([rnd(g, 2.5), disc(6.5, -50, -25), disc(7.5, 0, -41), disc(6.5, 50, -25), rnd(box(-44, 33, 44, 44), 2)])
def present():
    lines = unary_union([box(-9, -20, -5, 50), box(5, -20, 9, 50), box(-60, 1, 60, 5)])
    b = unary_union([rnd(box(-46, -16, 46, 3), 3), rnd(box(-40, 3, 40, 46), 3)]).difference(lines)
    loop = affinity.rotate(affinity.scale(disc(1), 20, 11), 28).difference(affinity.rotate(affinity.scale(disc(1), 11, 4.5), 28))
    return unary_union([b, affinity.translate(loop, -18, -29), affinity.translate(affinity.scale(loop, -1, 1, origin=(0, 0)), 18, -29), disc(6, 0, -21)])
def balloons():
    def one(x, y, k, t):
        g = unary_union([affinity.scale(disc(1), 22, 27), poly((-5, 33), (5, 33), (0, 24)), LineString([(0, 32), (3, 42), (-2, 52), (1, 62)]).buffer(1.4)]).difference(affinity.rotate(affinity.translate(affinity.scale(disc(1), 3.5, 8), -10, -9), 25, origin=(-10, -9)))
        return affinity.translate(affinity.rotate(affinity.scale(g, k, k, origin=(0, 0)), t, origin=(0, 0)), x, y)
    a = one(-20, -14, 0.95, -12); b_ = one(22, -4, 0.8, 12)
    return unary_union([a, b_.difference(a.buffer(3))])
def chest(): # the Plunder Chest: a round lid, metal bands and a lightning bolt on its front
    lid = rnd(Polygon([(-50, -4), (-50, -18), (-44, -31), (-32, -38), (32, -38), (44, -31), (50, -18), (50, -4)]), 4)
    body = rnd(box(-50, 1, 50, 38), 4)
    lines = unary_union([box(x - 2, -40, x + 2, 40) for x in (-33, 33)] + [box(-31, 17.5, -13, 20.5), box(13, 17.5, 31, 20.5)])
    bolt = Polygon([(5, -27), (-14, 3), (-2, 3), (-7, 27), (14, -5), (2, -5), (11, -27)])
    return unary_union([unary_union([lid, body]).difference(lines).difference(bolt.buffer(5)), bolt])
def clock(): # a solid face; the thin cuts fill up with the outline's ink: the rim's line, four marks, the hand
    body=disc(39,0,9).difference(disc(31,0,9).difference(disc(27.5,0,9)))
    cuts=[affinity.rotate(box(-1.8,-15,1.8,-9),a,(0,9)) for a in (90,180,270)]+[LineString([(0,9),(13,-6)]).buffer(2.6), disc(4.6,0,9)]
    body=body.difference(unary_union(cuts)); stem=box(-5,-37,5,-28); cap=rnd(box(-13,-50,13,-38),4)
    ears=[affinity.rotate(rnd(box(-6.5,-41,6.5,-32),3),a,(0,9)) for a in (-42,42)]
    return unary_union([body,stem,cap]+ears)
def wall(): return unary_union([rnd(box(x, y, x + 26, y + 20), 3) for x in (-42, -13, 16) for y in (-34, -10, 14)])
def play(): return rnd(poly((-28, -40), (42, 0), (-28, 40)), 5)
def cup(): # a trophy: a bowl with two ears, a stem and a foot, a star cut out
    bowl=rnd(unary_union([box(-26,-42,26,-18), affinity.scale(disc(26,0,-18),1,1.25)]),3); ears=unary_union([disc(17,x,-22).difference(disc(9,x,-22)) for x in (-29,29)])
    return unary_union([unary_union([bowl,ears]).difference(affinity.translate(affinity.scale(star(13),1,1),0,-18)), box(-6,8,6,28), rnd(box(-22,26,22,40),3)])
SHAPES = dict(cup=cup, clock=clock, wall=wall, play=play, moon=moon, pipe=pipe, cross=cross, open_door=open_door, way_out=way_out, boo=boo, crown=crown, present=present, balloons=balloons, download=download, code=code, die2=lambda: cube(4, 2, 10), die3=lambda: cube(5, 8, 7), chest=chest, star=star, bang=lambda: ring(bang()), ask=lambda: ring(ask()), note=lambda: ring(affinity.scale(note(), 0.72, 0.72)), 
    rocket=rocket, piece=piece, bomb=bomb, flag=flag, globe=globe, waves=waves, bubble=bubble, gear=gear, sliders=sliders, disk=disk, wrench=wrench, door=door, power=power, coin=coin, pad=pad)

# --- drawing ---
def mask(g, W, H):
    m = Image.new('L', (W, H)); d = ImageDraw.Draw(m)
    for q in getattr(g, 'geoms', [g]):
        if q.is_empty or q.geom_type != 'Polygon': continue
        d.polygon(list(q.exterior.coords), fill=255)
        for i in q.interiors: d.polygon(list(i.coords), fill=0)
    return m
def put(g, x, y, size, turn, W, H): # x, y and size in dp
    k = size / 100 * S
    g = affinity.rotate(g, turn, origin=(0, 0)); return mask(affinity.affine_transform(g, [k, 0, 0, k, x * S, y * S]), W, H)
def grad(W, H, stops):
    ys = np.linspace(0, 1, H); c = np.stack([np.interp(ys, [s[0] for s in stops], [s[1][i] for s in stops]) for i in range(3)], 1)
    return Image.fromarray(np.repeat(c[:, None, :], W, 1).astype('uint8'), 'RGB')
def mix(a, b, k): return tuple(int(a[i] + (b[i] - a[i]) * k) for i in range(3))
def shade(c, k): return mix(c, (255, 255, 255) if k > 0 else (18, 8, 48), abs(k))
def times(m, k): return m.point(lambda v: int(v * k))
def moved(m, dx, dy): return ImageChops.offset(m, int(dx * S), int(dy * S))
GOLD = [(0, (255, 246, 170)), (0.18, (255, 214, 64)), (0.55, (238, 164, 16)), (0.8, (255, 208, 60)), (1, (190, 110, 8))]
SILVER = [(0, (255, 255, 255)), (0.2, (226, 232, 250)), (0.55, (160, 168, 206)), (0.8, (226, 232, 250)), (1, (124, 128, 176))]
BRIGHT = [(0, (255, 255, 255)), (0.4, (255, 246, 190)), (0.6, (255, 226, 96)), (1, (255, 250, 214))]
INK = (34, 16, 78) # the logo's own dark
def lettering(text, size, W, H, cx, cy, bent):
    # each letter a little turned and up or down, as cartoon titles are
    f = ImageFont.truetype(FONT, int(size * S)); gap = size * S * 0.035; ws = [f.getlength(c) for c in text]
    x = cx * S - (sum(ws) + gap * (len(text) - 1)) / 2; m = Image.new('L', (W, H)); n = 0
    for c, w in zip(text, ws):
        if c != ' ':
            b = int(size * S * 1.8); t = Image.new('L', (b, b))
            ImageDraw.Draw(t).text((b / 2, b / 2 + size * S * 0.35), c, font=f, fill=255, anchor='ms')
            t = t.rotate((3.2, -2.6, 2.0, -3.4)[n % 4] * bent, Image.BICUBIC)
            full = Image.new('L', (W, H)); full.paste(t, (int(x + w / 2 - b / 2), int(cy * S - b / 2 + (-1, 1, 0.4, -0.6)[n % 4] * size * S * 0.022 * bent)))
            m = ImageChops.lighter(m, full); n += 1
        x += w + gap
    return m
def fatter(m, r): # by r dp, round
    a = np.asarray(m, np.float32); out = a.copy()
    for t in range(0, 360, 12):
        for q in (r, r * 0.55): out = np.maximum(out, np.roll(np.roll(a, round(math.sin(math.radians(t)) * q * S), 0), round(math.cos(math.radians(t)) * q * S), 1))
    return Image.fromarray(out.astype('uint8'))
def button(name, text, w, h, colour, items, frame, size, words, icon=None, text_y=0.5, on=False, see=None):
    W, H = (w + 2 * PAD) * S, (h + 2 * PAD) * S; im = Image.new('RGBA', (W, H)); R = 28 if h > 200 else 24 if h > 140 else 19; F = 8 if h > 140 else 6
    def plate(g, r): return mask(rr((PAD + g) * S, (PAD + g) * S, (PAD + w - g) * S, (PAD + h - g) * S, r * S), W, H)
    def lay(c, m):
        im.alpha_composite(Image.merge('RGBA', (*(c if isinstance(c, Image.Image) else Image.new('RGB', (W, H), c)).split(), m)))
    out = plate(0, R)
    if on: lay((255, 236, 130), fatter(out, 6).filter(ImageFilter.GaussianBlur(3 * S)))
    else: lay((14, 6, 44), times(moved(out, 0, 5).filter(ImageFilter.GaussianBlur(3 * S)), 0.55))
    lay(INK, fatter(out, 2.5)); lay(grad(W, H, BRIGHT if on else frame), out)
    lay(INK, times(plate(F - 1.5, R - F + 1.5), 0.75))
    inside = plate(F, R - F); base = shade(colour, 0.05) if on else colour
    face = Image.new('RGBA', (W, H)); face.paste(grad(W, H, [(0, shade(base, 0.32)), (0.5, base), (1, shade(base, -0.26))]), (0, 0))
    # fine lines across, as a television's
    d = ImageDraw.Draw(face, 'RGBA'); line = Image.new('RGBA', (W, H)); dl = ImageDraw.Draw(line)
    for y in range(0, H, 6 * S): dl.rectangle([0, y, W, y + 2 * S], fill=(255, 255, 255, 20))
    face.alpha_composite(line)
    for shape, x, y, big, turn, *more in items:
        m = put(SHAPES[shape](), PAD + x, PAD + y, big, turn, W, H)
        face.alpha_composite(Image.merge('RGBA', (*Image.new('RGB', (W, H), shade(base, -0.55)).split(), times(moved(m, 2.0, 2.8).filter(ImageFilter.GaussianBlur(1.0 * S)), 0.55))))
        face.alpha_composite(Image.merge('RGBA', (*grad(W, H, [(0, shade(base, 0.74)), (1, shade(base, 0.38))]).split(), times(m, 0.92 if not more else more[0]))))
    if see is None: lay(face.convert('RGB'), inside)
    else: # a window: the page's pictures are seen through it, in the button's colour and darker below for the words
        im.putalpha(ImageChops.subtract(im.getchannel('A'), inside)); y = np.clip((np.arange(H) / S - PAD) / h, 0, 1)
        tint = Image.fromarray(np.repeat((np.clip(see[1] * (0.35 + 0.9 * y), 0, 1) * (0.7 if on else 1) * 255)[:, None], W, 1).astype('uint8'))
        lay(see[0], ImageChops.multiply(tint, inside))
    # a shine along the top
    shine = ImageChops.multiply(plate(F + 2.5, R - F - 2.5), Image.fromarray(np.repeat(np.clip(1 - np.abs(np.arange(H) / S - PAD - F - 5) / 5, 0, 1)[:, None] * 150, W, 1).astype('uint8')))
    lay((255, 255, 255), times(shine, 0.6))
    cx, cy = PAD + w / 2, PAD + h * text_y
    if icon:
        m = put(SHAPES[icon[0]](), PAD + icon[1], PAD + icon[2], icon[3], icon[4], W, H)
        lay(INK, times(moved(fatter(m, 3), 0, 2.5), 0.45)); lay(INK, fatter(m, 2.8)); lay(grad(W, H, [(0, (255, 255, 255)), (0.5, (255, 255, 255)), (0.62, shade(colour, 0.72)), (1, shade(colour, 0.6))]), m)
    rows = text.split('/') # (one line or two)
    m = Image.new('L', (W, H))
    for k, row in enumerate(rows): m = ImageChops.lighter(m, lettering(row, size, W, H, cx, cy + (k - (len(rows) - 1) / 2) * size * 0.98, 1 if h > 150 else 0.3))
    edge = size * 0.085
    lay(INK, times(moved(fatter(m, edge * 1.9), 0, size * 0.09), 0.5))
    lay((255, 255, 255), fatter(m, edge * 1.75)); lay(INK, fatter(m, edge * 1.05))
    top, low = words; stops = []
    for k in range(len(rows)):
        mid = cy + (k - (len(rows) - 1) / 2) * size * 0.98; a, b = (mid - size * 0.42) * S / H, (mid + size * 0.42) * S / H
        stops += [(a, top), ((a + b) / 2, mix(top, low, 0.35)), (b, low)]
    lay(grad(W, H, stops), m)
    im = im.resize((W // 2, H // 2), Image.LANCZOS); im.save(f'{OUT}b_{name}{"_on" if on else ""}.png', optimize=True); return im
WHITE = ((255, 255, 255), (214, 226, 255)); YELLOW = ((255, 250, 170), (255, 186, 20))
B = [
    ('party', 'Party', 384, 176, (232, 62, 62), [('star', 50, 112, 122, -14), ('balloons', 328, 122, 100, 6), ('boo', 324, 40, 74, 8), ('star', 128, 30, 48, 10), ('ask', 206, 24, 58, -6), ('star', 268, 30, 28, 14),
        ('bang', 158, 152, 54, 10), ('star', 232, 152, 36, -10), ('star', 34, 28, 28, 10)], GOLD, 66, YELLOW),
    ('minigames', 'Minigames', 384, 176, (30, 160, 74), [('rocket', 62, 88, 122, 28), ('piece', 150, 28, 54, 12), ('piece', 226, 148, 58, -20), ('bomb', 326, 126, 96, 8), ('piece', 338, 34, 62, 30),
        ('star', 250, 30, 38, -10), ('star', 146, 148, 32, 16), ('star', 202, 24, 26, 12)], GOLD, 56, WHITE),
    ('online', 'Online', 384, 176, (34, 122, 232), [('globe', 58, 112, 132, -12), ('waves', 74, 24, 54, -16), ('bubble', 322, 40, 92, 6), ('pad', 322, 134, 104, -10), ('star', 164, 30, 38, -10),
        ('star', 200, 152, 40, 14), ('bubble', 236, 26, 44, -8), ('star', 142, 146, 26, 0)], GOLD, 64, YELLOW),
    ('load', 'Load Game', 224, 122, (240, 134, 24), [('disk', 36, 82, 88, -12), ('disk', 192, 38, 78, 14), ('star', 100, 20, 38, -10), ('star', 148, 104, 40, 14), ('star', 206, 98, 28, -8), ('star', 40, 22, 24, 8)], SILVER, 38, WHITE),
    ('game', 'Game Options', 224, 122, (16, 160, 170), [('die3', 38, 80, 94, -12), ('die2', 190, 38, 84, 14), ('ask', 98, 20, 50, -10), ('bang', 134, 102, 50, 10), ('star', 38, 20, 26, -12), ('star', 194, 100, 36, 14)], SILVER, 32, WHITE),
    ('options', 'Options', 224, 122, (128, 84, 226), [('gear', 46, 97, 38, 10), ('star', 98, 102, 24, -10), ('gear', 194, 36, 86, 0), ('gear', 104, 18, 40, 12), ('pad', 160, 104, 66, -10), ('star', 38, 20, 26, 8)], SILVER, 42, WHITE),
    ('mods', 'Mods', 224, 122, (226, 66, 150), [('wrench', 40, 76, 104, 0), ('code', 108, 20, 48, -8), ('star', 184, 30, 46, 14), ('download', 184, 95, 44, 0), ('star', 126, 102, 32, -10), ('star', 34, 22, 26, 8)], SILVER, 46, WHITE),
    ('exit', 'Exit Game', 224, 122, (92, 104, 142), [('moon', 112, 61, 112, 0), ('star', 52, 24, 28, -10), ('star', 176, 100, 30, 12), ('star', 190, 26, 22, 8), ('star', 40, 98, 22, 10)], SILVER, 40, WHITE),
    ('back', 'Back', 224, 96, (92, 104, 142), [('star', 40, 24, 26, -10), ('star', 186, 72, 30, 12)], SILVER, 40, WHITE),
]
# The Minigames page's (ultimate_modes.inl): windows
M = [('m_free', 'Free Play', (30, 160, 74), YELLOW, 60, 'play', 74, ((20, 110, 50), 0.36)), ('m_tour', 'Tournament', (34, 122, 232), WHITE, 56, 'crown', 74, ((20, 60, 150), 0.42)),
    ('m_all', 'Play All', (128, 84, 226), WHITE, 60, 'wall', 74, ((110, 50, 170), 0.42)), ('m_speed', 'Speedrun', (240, 134, 24), YELLOW, 60, 'clock', 84, ((150, 60, 10), 0.42)),
    ('m_challenge', 'Challenges', (226, 66, 110), WHITE, 58, 'cup', 80, ((140, 20, 70), 0.42)), ('m_puzzle', 'Puzzle Party Pro', (34, 122, 232), YELLOW, 50, 'clock', 84, ((20, 60, 150), 0.42)),
    ('m_drive', "Driver's Ed", (92, 104, 142), YELLOW, 60, 'clock', 84, ((30, 36, 66), 0.36)), ('m_rope', 'Hot Rope Jump', (200, 60, 20), YELLOW, 54, 'crown', 74, ((110, 20, 0), 0.30))]
if __name__ == '__main__':
    for n, t, c, words, size, icon, big, see in M:
        for on in (False, True): button(n, t, 520, 236, c, [], GOLD, size, words, (icon, 260, 82, big, 0), 0.68, on, see)
    import os
    os.makedirs(OUT, exist_ok=True); sheet = Image.new('RGB', (1250, 360), (60, 44, 150)); x, y = 15, 8
    for b in B:
        n = button(*b); button(*b, on=True); k = (n.width // 2, n.height // 2); n = n.resize(k, Image.LANCZOS)
        if b[0] == 'load': x, y = 15, 204
        sheet.paste(n, (x, y), n)
        x += k[0] + (-2 if y < 100 else -5)
    sheet.save('tmp/buttons.png')
