# MP2's and MP3's models (FORM HBIN): reads one, draws it, for the costumes' design (tools/costumes.py).
import struct, sys, math, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpfs
import numpy as np
from PIL import Image
def u16(d, a): return d[a] << 8 | d[a + 1]
def f32(d, a): return struct.unpack('>f', d[a:a + 4])[0]
def chunks(d):
    size = struct.unpack('>I', d[4:8])[0] + 8; at = 12; o = []
    while at + 8 <= size:
        n = struct.unpack('>I', d[at + 4:at + 8])[0]; o.append((d[at:at + 4].decode('latin1'), at + 8, n)); at += 8 + n + (n & 1)
    return o
class Hmf:
    def __init__(s, d):
        s.d = d; s.ch = chunks(d); g = lambda t: [(a, n) for c, a, n in s.ch if c == t]
        a, n = g('STRG')[0]; k = u16(d, a); L = d[a + 2:a + 2 + k]; at = a + 2 + k; s.names = []
        for l in L: s.names.append(d[at:at + l].decode('latin1')); at += l
        a, n = g('COL1')[0]; s.colors = [tuple(d[a + 2 + 4 * i:a + 6 + 4 * i]) for i in range(u16(d, a))]
        a, n = g('MAT1')[0]; s.mats = [[u16(d, a + 2 + 12 * i + 2 * k) for k in range(6)] for i in range(u16(d, a))]
        s.atr = []
        if g('ATR1'):
            a, n = g('ATR1')[0]; at = a + 2
            for i in range(u16(d, a)): z = u16(d, at) + 2; s.atr.append(d[at:at + z]); at += z
        a, n = g('VTX1')[0]; s.vscale = f32(d, a + 4); s.v = []
        for i in range(u16(d, a)):
            o = a + 8 + 9 * i; s.v.append((struct.unpack('>3h', d[o:o + 6]), struct.unpack('>3b', d[o + 6:o + 9])))
        a, n = g('FAC1')[0]; s.fhead = d[a:a + 8]; at = a + 8; s.f = []
        while at < a + n and len(s.f) < u16(d, a):
            t = d[at]; k = {0x16: 3, 0x35: 4}.get(t, 2); st = 12 if k > 2 else 4; at += 1; vs = []
            for j in range(k):
                vs.append((u16(d, at), u16(d, at + 2), f32(d, at + 4) if k > 2 else 0, f32(d, at + 8) if k > 2 else 0)); at += st
            m = u16(d, at); at += 2; tex = 0xFFFF
            if k > 2: tex = u16(d, at); at += 2
            at += 1
            s.f.append((t, vs, m, tex))
        a, n = g('OBJ1')[0]; s.objs = []; at = a + 4; s.objhead = d[a:a + 4]
        for i in range(u16(d, a)): z = u16(d, at) + 2; s.objs.append(d[at:at + z]); at += z
        s.tex = {}; pals = {}
        for a, n in g('PAL1'): pals[u16(d, a)] = (a, n)
        s.pics = []
        for a, n in g('BMP1'):
            i, fmt = u16(d, a), d[a + 2:a + 4]; s.pics.append((i, a, n, d[a:a + 20].hex(' ', 2)))
        s.pals = pals; s.bmps = {u16(d, a): (a, n) for a, n in g('BMP1')}
    def palette(s, i):
        a, n = s.pals[i]; return [tuple(s.d[a + 4 + 4 * k:a + 8 + 4 * k]) for k in range(u16(s.d, a + 2))]
    def picture(s, i):  # (h, w, 4)
        a, n = s.bmps[i]; d = s.d; w, h = u16(d, a + 5), u16(d, a + 7)
        if d[a + 3] == 0x27: return np.frombuffer(bytes(d[a + 13:a + 13 + w * h * 4]), np.uint8).reshape(h, w, 4)
        pal = s.palette(u16(d, a + 9)); size = struct.unpack('>I', d[a + 13:a + 17])[0]; px = d[a + 17:a + 17 + size]
        if size * 2 == w * h: ix = [v for b in px for v in (b >> 4, b & 15)]
        else: ix = list(px)
        pal = pal + [(255, 0, 255, 255)] * (256 - len(pal))
        return np.array([pal[v] for v in ix[:w * h]], np.uint8).reshape(h, w, 4)
    def texture(s, atr): return None if atr == 0xFFFF else u16(s.atr[atr], 10)
def world(m):  # every object's faces in the model's rest pose: (object name, matrix, first face, faces)
    byname = {}; out = []; kids = set(); G = {}; O = {}
    for r in m.objs:
        t, nid = r[2], u16(r, 3); b = r[5:]
        if t == 0x3D:
            c = u16(b, 0); ch = [u16(b, 2 + 2 * k) for k in range(c)]; fl = struct.unpack('>9f', b[2 + 2 * c:2 + 2 * c + 36]); G[nid] = (ch, fl); kids |= set(ch)
        elif t == 0x3A: O[nid] = (u16(b, 1), u16(b, 3), b)
    def mat(fl):  # MP3: scale? the first nine numbers: translate, rotate (degrees), scale
        t, r, sc = fl[0:3], fl[3:6], fl[6:9]
        x, y, z = [math.radians(v) for v in r]
        Rx = np.array([[1, 0, 0], [0, math.cos(x), -math.sin(x)], [0, math.sin(x), math.cos(x)]])
        Ry = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
        Rz = np.array([[math.cos(z), -math.sin(z), 0], [math.sin(z), math.cos(z), 0], [0, 0, 1]])
        M = np.eye(4); M[:3, :3] = Rz @ Ry @ Rx @ np.diag(sc); M[:3, 3] = t
        return M
    def walk(i, M):
        if i in G:
            ch, fl = G[i]; N = M @ mat(fl)
            for c in ch: walk(c, N)
        elif i in O: out.append((m.names[i], M, O[i][0], O[i][1]))
    for i in G:
        if i not in kids: walk(i, np.eye(4))
    return out
def load(rom, dr, f, game=3): return Hmf(mpfs.read(open(os.path.join(os.path.dirname(__file__), '..', 'roms', ['marioparty', 'marioparty2', 'marioparty3'][game - 1] + '.us.z64'), 'rb').read(), mpfs.FS[game], dr, f))

def draw(m, yaw=20, pitch=10, size=480, zoom=None, center=None, back=(70, 80, 110), extra=None):
    """The model in its rest pose, lit softly, from the front turned by yaw."""
    img = np.zeros((size, size, 3)); img[:] = back; zb = np.full((size, size), -1e9)
    tris = []
    for name, M, first, count in world(m):
        N = M[:3, :3]
        for t, vs, mat, atr in m.f[first:first + count]:
            if len(vs) < 3: continue
            P = [M @ np.array([*[c * m.vscale for c in m.v[i][0]], 1.0]) for i, c, u, v in vs]
            n = [N @ np.array(m.v[i][1], float) for i, c, u, v in vs]
            uv = [(u, v) for i, c, u, v in vs]
            for k in range(1, len(vs) - 1): tris.append(([P[0][:3], P[k][:3], P[k + 1][:3]], [n[0], n[k], n[k + 1]], [uv[0], uv[k], uv[k + 1]], mat, m.texture(atr)))
    allp = np.array([p for t in tris for p in t[0]])
    y, p = math.radians(yaw), math.radians(pitch)
    R = np.array([[1, 0, 0], [0, math.cos(p), -math.sin(p)], [0, math.sin(p), math.cos(p)]]) @ np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
    c = np.array(center) if center is not None else (allp.min(0) + allp.max(0)) / 2
    z = zoom or size * 0.9 / (allp.max(0) - allp.min(0)).max()
    L = np.array([0.3, 0.6, 0.75]); L = L / np.linalg.norm(L); tex = {}
    for P, n, uv, mat, tx in tris:
        S = [(R @ (q - c)) * z for q in P]; S = [(size / 2 + q[0], size / 2 - q[1], q[2]) for q in S]
        (x0, y0, z0), (x1, y1, z1), (x2, y2, z2) = S
        det = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        if det >= 0: continue  # (away from the eye)
        if tx is not None and tx not in tex: tex[tx] = m.picture(tx).astype(float)
        col = np.array(m.colors[m.mats[mat][0]][:3] if False else m.colors[m.mats[mat][1]][:3], float)
        lx, hx, ly, hy = max(0, int(min(x0, x1, x2))), min(size - 1, int(max(x0, x1, x2)) + 1), max(0, int(min(y0, y1, y2))), min(size - 1, int(max(y0, y1, y2)) + 1)
        if lx > hx or ly > hy: continue
        X, Y = np.meshgrid(np.arange(lx, hx + 1) + .5, np.arange(ly, hy + 1) + .5)
        a = ((x1 - X) * (y2 - Y) - (x2 - X) * (y1 - Y)) / det; b = ((x2 - X) * (y0 - Y) - (x0 - X) * (y2 - Y)) / det; g = 1 - a - b
        ok = (a >= -1e-6) & (b >= -1e-6) & (g >= -1e-6); Z = a * z0 + b * z1 + g * z2; sub = zb[ly:hy + 1, lx:hx + 1]; ok &= Z > sub
        if not ok.any(): continue
        nn = sum(w[..., None] * (R @ v) for w, v in zip((a, b, g), n)); nn = nn / (np.linalg.norm(nn, axis=-1, keepdims=True) + 1e-9)
        light = 0.45 + 0.6 * np.clip(nn @ L, 0, 1)
        if tx is not None:
            t = tex[tx]; h, w = t.shape[:2]
            U = a * uv[0][0] + b * uv[1][0] + g * uv[2][0]; V = a * uv[0][1] + b * uv[1][1] + g * uv[2][1]
            px = t[np.clip(np.floor(V * h).astype(int), 0, h - 1), np.clip(np.floor(U * w).astype(int), 0, w - 1)]; ok &= px[..., 3] > 40; base = px[..., :3]
        else: base = np.broadcast_to(col, (*X.shape, 3))
        out = np.clip(base * light[..., None], 0, 255); reg = img[ly:hy + 1, lx:hx + 1]; reg[ok] = out[ok]; sub[ok] = Z[ok]
    return Image.fromarray(img.astype(np.uint8))
def sheet(ims, cols, path):
    w, h = ims[0].size; W = Image.new('RGB', (w * cols, h * ((len(ims) + cols - 1) // cols)))
    for i, im in enumerate(ims): W.paste(im, ((i % cols) * w, (i // cols) * h))
    W.save(path)

# --- making one from parts of others ---
class Edit(Hmf):
    """A model to change: obj[name] its faces [type, [[(x, y, z) in units, normal, u, v]..], material, attribute], tex: id -> (palette, picture as indices)."""
    def __init__(s, d):
        super().__init__(d); s.obj = {}
        for r in s.objs:
            if r[2] == 0x3A:
                b = r[5:]; a, c = u16(b, 1), u16(b, 3)
                s.obj[s.names[u16(r, 3)]] = [[f[0], [[tuple(q * s.vscale for q in s.v[i][0]), s.v[i][1], u, v] for i, cc, u, v in f[1]], f[2], f[3]] for f in s.f[a:a + c]]
        s.raw = {t: (bytes(s.d[a:a + n]), bytes(s.d[s.pals[p][0]:s.pals[p][0] + s.pals[p][1]]) if (p := u16(s.d, a + 9)) in s.pals and s.d[a + 3] != 0x27 else None) for t, (a, n) in s.bmps.items()}
    def tid(s, f): return None if f[3] == 0xFFFF else u16(s.atr[f[3]], 10)
    def take_texture(s, other, t, recolor=None):  # another model's picture, its colours changed by recolor(r, g, b)
        n = max([300] + [k + 2 for k in s.raw]); bmp, pal = other.raw[t]; bmp = bytearray(bmp); bmp[0:2] = struct.pack('>H', n)
        if pal is not None:
            bmp[9:11] = struct.pack('>H', n + 1); pal = bytearray(pal); pal[0:2] = struct.pack('>H', n + 1)
            if recolor:
                for k in range(u16(pal, 2)): pal[4 + 4 * k:7 + 4 * k] = bytes(max(0, min(255, int(c))) for c in recolor(*pal[4 + 4 * k:7 + 4 * k]))
            pal = bytes(pal)
        s.raw[n] = (bytes(bmp), pal); a = bytearray(next(x for x in other.atr if u16(x, 10) == t)); a[10:12] = struct.pack('>H', n); s.atr.append(bytes(a)); return len(s.atr) - 1
    def new_material(s, rgb):
        s.colors.append((*[int(c) for c in rgb], 255)); m = list(s.mats[0]); m[1] = len(s.colors) - 1; m[0] = 0; s.mats.append(m); return len(s.mats) - 1
    def write(s):
        verts, ix, faces = [], {}, []; rng = {}
        top = max(abs(q) for o in s.obj.values() for f in o for v in f[1] for q in v[0]); sc = top / 32000
        for r in s.objs:
            if r[2] != 0x3A: continue
            n = s.names[u16(r, 3)]; rng[n] = (len(faces), len(s.obj[n]))
            for f in s.obj[n]:
                F = [f[0], []]
                for p, nn, u, v in f[1]:
                    k = (tuple(int(round(q / sc)) for q in p), tuple(nn), n)
                    if k not in ix: ix[k] = len(verts); verts.append(k)
                    F[1].append((ix[k], u, v))
                faces.append((F, f[2], f[3]))
        V = struct.pack('>HHf', len(verts), 1, sc) + b''.join(struct.pack('>3h3b', *p, *n) for p, n, _ in verts)
        F = struct.pack('>H', len(faces)) + s.fhead[2:]
        for (t, vs), m, a in faces:
            F += bytes([t])
            for i, u, v in vs: F += struct.pack('>HHff', i, 0xFFFF if True else 0, u, v) if len(vs) > 2 else struct.pack('>HH', i, 0xFFFF)
            F += struct.pack('>H', m) + (struct.pack('>H', a) if len(vs) > 2 else b'') + b'\0'
        O = s.objhead
        for r in s.objs:
            if r[2] == 0x3A: r = bytearray(r); r[6:10] = struct.pack('>HH', *rng[s.names[u16(r, 3)]]); r = bytes(r)
            O += r
        used = {u16(s.atr[f[3]], 10) for o in s.obj.values() for f in o if f[3] != 0xFFFF}
        out = b''; done = set()
        def chunk(t, b): return t.encode('latin1') + struct.pack('>I', len(b)) + b + (b'\0' if len(b) & 1 else b'')
        for c, a, n in s.ch:
            b = bytes(s.d[a:a + n])
            if c == 'OBJ1': b = O
            elif c == 'COL1': b = struct.pack('>H', len(s.colors)) + b''.join(bytes(x) for x in s.colors)
            elif c == 'MAT1': b = struct.pack('>H', len(s.mats)) + b''.join(struct.pack('>6H', *x) for x in s.mats)
            elif c == 'ATR1': b = struct.pack('>H', len(s.atr)) + b''.join(s.atr)
            elif c == 'VTX1': b = V
            elif c == 'FAC1': b = F
            elif c in ('BMP1', 'PAL1'):
                if 'pics' not in done:
                    done.add('pics'); ids = list(s.raw)
                    for t in ids: out += chunk('BMP1', s.raw[t][0])
                    for t in ids: out += chunk('PAL1', s.raw[t][1]) if s.raw[t][1] else b''
                continue
            out += chunk(c, b)
        return bytes(s.d[0:4]) + struct.pack('>I', len(out) + 4) + bytes(s.d[8:12]) + out
def rom(game): return open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'roms', ['marioparty', 'marioparty2', 'marioparty3'][game - 1] + '.us.z64'), 'rb').read()
def edit(dr, f, game=3): return Edit(mpfs.read(rom(game), mpfs.FS[game], dr, f))
