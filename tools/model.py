"""Mario Party FORM models: read and draw. model.py OUT.png G:DIR:FILE [G:DIR:FILE ...]  (three views each)"""
import sys, os, struct, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import form
import numpy as np
from PIL import Image, ImageDraw
U = struct.unpack_from
class Model: pass
def parse(x):
    m = Model(); m.names = form.names(x); m.objs = {}; m.order = []; m.tex = {}; m.pal = {}; m.faces = []; m.atr = []; m.mat = []; m.col = []; m.raw = x
    for t, n, a in form.chunks(x):
        b = x[a:a + n]
        if t == "OBJ1":
            at = 4
            while at + 5 <= n:
                sz, ty, idx = U(">HBH", b, at); r = b[at + 5:at + 2 + sz]; o = dict(type=ty, raw=r, kids=[])
                if ty in (0x3D, 0x10):
                    c = U(">H", r, 0 if ty == 0x3D else 0)[0]; o["kids"] = list(U(">%dH" % c, r, 2)) if ty == 0x3D else [1]
                    o["trs"] = U(">9f", r, 2 + 2 * c) if ty == 0x3D else (0, 0, 0, 0, 0, 0, 1, 1, 1)
                elif ty == 0x3A:
                    o["faces"] = U(">HH", r, 1); o["trs"] = U(">9f", r, 5) if len(r) >= 41 else None
                m.objs[idx] = o; m.order.append(idx); at += 2 + sz
        elif t == "VTX1":
            c = U(">H", b, 0)[0]; m.scale = U(">f", b, 4)[0]; v = np.frombuffer(b, dtype=np.dtype([("p", ">i2", 3), ("n", "i1", 3)]), count=c, offset=8)
            m.v = v["p"].astype(float) * m.scale; m.n = v["n"].astype(float)
        elif t == "FAC1":
            c = U(">H", b, 0)[0]; at = 8
            for _ in range(c):
                ty = b[at]; k = {0x16: 3, 0x30: 3, 0x35: 4}.get(ty)
                if k is None: raise ValueError("face type %02X at %X/%X" % (ty, at, n))
                vs = [U(">Hhff", b, at + 1 + 12 * i) for i in range(k)]; at += 1 + 12 * k
                mat, atr, z = U(">hhB", b, at); at += 5
                m.faces.append((ty, vs, atr, mat, z))
            m.fac_end = (at, n)
        elif t == "COL1": m.col = [tuple(b[2 + 4 * i:6 + 4 * i]) for i in range(U(">H", b)[0])]
        elif t == "MAT1": m.mat = [b[2 + 12 * i:14 + 12 * i] for i in range(U(">H", b)[0])]
        elif t == "ATR1": m.atr = [U(">H", b, 2 + 13 * i + 10)[0] for i in range(U(">H", b)[0])]
        elif t == "BMP1": m.tex[U(">H", b)[0]] = b
        elif t == "PAL1": m.pal[U(">H", b)[0]] = b
    m.images = {g: image(m, b) for g, b in m.tex.items()}
    return m
def image(m, b):
    g, fmt, pc, w, h = U(">HHBHH", b); d = b[17:]; 
    if fmt == 0x128:
        p = m.pal.get(U(">H", b, 9)[0]); n = U(">H", p, 2)[0]; bpp = 8 if len(d) >= w * h else 4
        c = np.zeros((256, 4), np.uint8); raw = np.frombuffer(p, np.uint8)[4:]
        raw = raw[:len(raw) // 4 * 4].reshape(-1, 4); c[:len(raw)] = raw
        i = np.frombuffer(d, np.uint8)
        if bpp == 4: i = np.stack([i >> 4, i & 15], 1).reshape(-1)
        return c[i[:w * h]].reshape(h, w, 4)
    return np.full((max(h, 1), max(w, 1), 4), 200, np.uint8)
def mat(t):
    x, y, z = [math.radians(a) for a in t[3:6]]; cx, sx, cy, sy, cz, sz = math.cos(x), math.sin(x), math.cos(y), math.sin(y), math.cos(z), math.sin(z)
    X = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]]); Y = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]); Z = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    M = np.eye(4); M[:3, :3] = Z @ Y @ X @ np.diag(t[6:9]); M[:3, 3] = t[:3]; return M
def tris(m):
    out = []
    def walk(i, M, d):
        o = m.objs.get(i)
        if not o or d > 40: return
        if o.get("trs"): M = M @ mat(o["trs"])
        if o["type"] == 0x3A:
            s, c = o["faces"]
            for f in m.faces[s:s + c]:
                p = [(M[:3, :3] @ m.v[q[0]] + M[:3, 3]) if q[0] < len(m.v) else np.zeros(3) for q in f[1]]; uv = [(q[2], q[3]) for q in f[1]]; ms = [q[1] for q in f[1]]
                for k in range(len(p) - 2): out.append(([p[0], p[k + 1], p[k + 2]], [uv[0], uv[k + 1], uv[k + 2]], f[2], f[3], i))
        for k in o["kids"]: walk(k, M, d + 1)
    kids = {k for o in m.objs.values() for k in o["kids"]}
    for i in m.order:
        if i not in kids and m.objs[i]["type"] in (0x3D, 0x10, 0x3A): walk(i, np.eye(4), 0)
    return out
def colour(m, mt):
    try: return np.array(m.col[U(">H", m.mat[mt], 2)[0] if len(m.mat[mt]) >= 4 else 0][:3], float)
    except Exception: return np.array([200, 200, 200.])
def draw(m, size=150, views=((0, 0), (90, 0), (180, 0))):
    T = tris(m)
    if not T: return Image.new("RGB", (size * len(views), size), (120, 0, 0))
    P = np.array([t[0] for t in T]); lo, hi = P.reshape(-1, 3).min(0), P.reshape(-1, 3).max(0); mid = (lo + hi) / 2; ext = max((hi - lo).max(), 1e-6)
    out = Image.new("RGB", (size * len(views), size))
    for vi, (ya, _) in enumerate(views):
        a = math.radians(ya); R = np.array([[math.cos(a), 0, math.sin(a)], [0, 1, 0], [-math.sin(a), 0, math.cos(a)]])
        img = np.full((size, size, 3), 90, np.uint8); zb = np.full((size, size), -1e9)
        for k, t in enumerate(T):
            q = (P[k] - mid) @ R.T * (size * .92 / ext); x = q[:, 0] + size / 2; y = size / 2 - q[:, 1]; z = q[:, 2]
            x0, x1, y0, y1 = int(max(0, math.floor(x.min()))), int(min(size - 1, math.ceil(x.max()))), int(max(0, math.floor(y.min()))), int(min(size - 1, math.ceil(y.max())))
            if x1 < x0 or y1 < y0: continue
            den = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2])
            if abs(den) < 1e-9: continue
            X, Y = np.meshgrid(np.arange(x0, x1 + 1), np.arange(y0, y1 + 1))
            A = ((y[1] - y[2]) * (X - x[2]) + (x[2] - x[1]) * (Y - y[2])) / den; B = ((y[2] - y[0]) * (X - x[2]) + (x[0] - x[2]) * (Y - y[2])) / den; C = 1 - A - B
            Z = A * z[0] + B * z[1] + C * z[2]; ok = (A >= -.01) & (B >= -.01) & (C >= -.01) & (Z > zb[y0:y1 + 1, x0:x1 + 1])
            if not ok.any(): continue
            nn = np.cross(q[1] - q[0], q[2] - q[0]); sh = .65 + .35 * abs(nn[2]) / (np.linalg.norm(nn) + 1e-9)
            g = m.atr[t[2]] if 0 <= t[2] < len(m.atr) else None
            if g in m.images:
                im = m.images[g]; u = A * t[1][0][0] + B * t[1][1][0] + C * t[1][2][0]; v = A * t[1][0][1] + B * t[1][1][1] + C * t[1][2][1]
                c = im[(np.floor(v * im.shape[0]).astype(int)) % im.shape[0], (np.floor(u * im.shape[1]).astype(int)) % im.shape[1]]; ok &= c[..., 3] > 60; c = c[..., :3] * sh
            else: c = np.broadcast_to(colour(m, t[3]) * sh, X.shape + (3,))
            img[y0:y1 + 1, x0:x1 + 1][ok] = c[ok].astype(np.uint8); zb[y0:y1 + 1, x0:x1 + 1][ok] = Z[ok]
        out.paste(Image.fromarray(img), (vi * size, 0))
    return out
def sheet(path, items, cols=4, size=150):
    rows = -(-len(items) // cols); W = size * 3; S = Image.new("RGB", (cols * W, rows * (size + 12))); d = ImageDraw.Draw(S)
    for k, (label, x) in enumerate(items):
        X, Y = k % cols * W, k // cols * (size + 12)
        try: S.paste(draw(parse(x), size), (X, Y + 12))
        except Exception as e: label += " " + repr(e)[:60]
        d.text((X + 2, Y), label, fill=(255, 255, 0))
    S.save(path)
if __name__ == "__main__":
    it = []
    for a in sys.argv[2:]:
        g, dd, f = a.split(":"); it.append((a, form.data(int(g), int(dd, 16), int(f, 16))))
    sheet(sys.argv[1], it)
