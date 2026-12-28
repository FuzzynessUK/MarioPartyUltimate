"""Waluigi's / Daisy's model on Luigi's / Peach's skeleton (prototype of the helpers' mpu_rerig.h).
rerig.py OUT.png GAME w|d MOTION[@FRAME] ...   rows: the stand-in, the old conversion, the re-rigged model"""
import sys, os, struct, copy, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import form, model, numpy as np
from PIL import Image, ImageDraw
U = struct.unpack_from
def R(a):  # rows, v * R
    x, y, z = np.radians(a); sx, cx, sy, cy, sz, cz = math.sin(x), math.cos(x), math.sin(y), math.cos(y), math.sin(z), math.cos(z)
    return np.array([[cy*cz, cy*sz, -sy], [sx*sy*cz-cx*sz, sx*sy*sz+cx*cz, sx*cy], [cx*sy*cz+sx*sz, cx*sy*sz-sx*cz, cx*cy]])
def ang(m):
    y = math.asin(max(-1, min(1, -m[0][2])))
    if abs(math.cos(y)) > 1e-5: x, z = math.atan2(m[1][2], m[2][2]), math.atan2(m[0][1], m[0][0])
    else: x, z = 0, math.atan2(-m[1][0], m[1][1])
    return [math.degrees(v) for v in (x, y, z)]
class Rig:
    def __init__(s, m):
        s.m = m; s.ids = [i for i in m.order if m.objs[i]["type"] == 0x3D]; s.num = {i: n for n, i in enumerate(s.ids)}
        s.rest = [list(m.objs[i]["trs"]) for i in s.ids]; s.par = [-1] * len(s.ids); s.walk = []
        def w(i, p):
            s.walk.append(s.num[i]); s.par[s.num[i]] = p
            for k in m.objs[i]["kids"]:
                if k in s.num: w(k, s.num[i])
        w(s.ids[0], -1)
def tracks(x):
    out = []
    val, tim = U(">I", x, 20)[0], U(">I", x, 16)[0]
    for t in range(U(">H", x, 8)[0]):
        r = U(">I", x, 24 + 4 * t)[0]; node, fk, fv, ke = U(">4H", x, r + 8)
        g = {0x17: 0, 0x4C: 1, 0x1B: 2}.get(x[r]); a = x[r + 1] - 0x45
        if g is None or not 0 <= a <= 2 or not node & 0x8000: continue
        out.append((node & 0x7FFF, g * 3 + a, [U(">H", x, tim + 2 * (fk + j))[0] for j in range(ke)], [U(">3f", x, val + 4 * (fv + 3 * j)) for j in range(ke)]))
    return out
def pose(x, rest, f):
    p = [list(r) for r in rest]
    for b, c, t, v in tracks(x):
        if b < len(p): p[b][c] = float(np.interp(f, t, [q[0] for q in v]))
    return p
def world(rig, p):
    W = [None] * len(p); T = [None] * len(p)
    for b in rig.walk:
        q = rig.par[b]; r = R(p[b][3:6]); W[b] = r if q < 0 else r @ W[q]; T[b] = np.array(p[b][:3]) @ (np.eye(3) if q < 0 else W[q]) + (0 if q < 0 else T[q])
    return W, T
def turn(a, b):  # least rotation taking direction a to b (rows)
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b); v = np.cross(a, b); c = a @ b
    if c < -.9999: return np.eye(3)
    K = np.array([[0, v[2], -v[1]], [-v[2], 0, v[0]], [v[1], -v[0], 0]]); return np.eye(3) + K + K @ K / (1 + c)
def rerig(own, st, own_idle, st_idle, align=True):
    """own's bones by st's walk; returns A per st bone and the new rest"""
    to = dict(zip(st.walk, own.walk)); po = pose(own_idle, own.rest, 0); ps = pose(st_idle, st.rest, 0)
    Wo, To = world(own, po); Ws, Ts = world(st, ps); n = len(st.walk); D = [np.eye(3)] * n; A = [None] * n
    for b in st.walk:
        kids = [k for k in range(n) if st.par[k] == b]; p = st.par[b]
        if align and len(kids) == 1 and p >= 0:
            k = kids[0]; D[b] = turn(To[to[k]] - To[to[b]], Ts[k] - Ts[b])
        A[b] = Wo[to[b]] @ D[b] @ Ws[b].T
    new = []
    for b in range(n):
        o = own.rest[to[b]]; p = st.par[b]; t = np.array(o[:3]) if p < 0 else np.array(o[:3]) @ A[p]
        new.append(list(t) + list(st.rest[b][3:6]) + list(o[6:9]))
    return to, A, new
def apply(own, st, to, A, new):
    m = copy.deepcopy(own.m)
    for b in range(len(new)):
        i = own.ids[to[b]]; m.objs[i]["trs"] = tuple(new[b])
        for k in own.m.objs[i]["kids"]:
            o = own.m.objs[k]
            if o["type"] == 0x3A:
                s, c = o["faces"]; vs = {q[0] for f in own.m.faces[s:s + c] for q in f[1]}
                for v in vs: m.v[v] = own.m.v[v] @ A[b]
    return m
def posed(m, ids, p):
    m = copy.deepcopy(m)
    for i, q in zip(ids, p): m.objs[i]["trs"] = tuple(q)
    return m
def moved(x, st, new, f):
    p = pose(x, st.rest, f); out = []
    for b, q in enumerate(p):
        out.append([new[b][a] + q[a] - st.rest[b][a] for a in range(3)] + q[3:6] + [new[b][6 + a] * q[6 + a] / (st.rest[b][6 + a] or 1) for a in range(3)])
    return out
if __name__ == "__main__":
    out, g, who = sys.argv[1], int(sys.argv[2]), sys.argv[3]
    sd = {(2, "w"): 3, (2, "d"): 7, (1, "w"): 2, (1, "d"): 6}[g, who]; od, of, idle = (8, 160, (8, 0)) if who == "w" else (9, 0, (7, 0))
    st = Rig(model.parse(form.data(g, sd, 0xD1 if g == 2 else 0x9E))); own = Rig(model.parse(form.data(3, od, of)))
    si, oi = form.data(g, sd, 0), form.data(3, *idle); S = 200; rows = []
    a = rerig(own, st, oi, si, False); b = rerig(own, st, oi, si, True); ma = apply(own, st, *a); mb = apply(own, st, *b); to = a[0]
    po, ps = pose(oi, own.rest, 0), pose(si, st.rest, 0)
    for spec in sys.argv[4:]:
        n, _, f = spec.partition("@"); f = float(f or 0); x = form.data(g, sd, int(n, 16)); p = pose(x, st.rest, f)
        old = [None] * len(p)
        for k in range(len(p)):
            r = R(po[to[k]][3:6]) @ R(ps[k][3:6]).T @ R(p[k][3:6]); old[to[k]] = [own.rest[to[k]][q] + p[k][q] - st.rest[k][q] for q in range(3)] + ang(r) + list(own.rest[to[k]][6:9])
        idsn = [own.ids[to[k]] for k in range(len(p))]
        ims = [posed(st.m, st.ids, p), posed(own.m, own.ids, old), posed(ma, idsn, moved(x, st, a[2], f)), posed(mb, idsn, moved(x, st, b[2], f))]
        rows.append((spec, [model.draw(i, S, ((0, 0), (90, 0))) for i in ims]))
    W = S * 2; I = Image.new("RGB", (W * 4, (S + 12) * len(rows))); d = ImageDraw.Draw(I)
    for k, (l, ims) in enumerate(rows):
        for j, i in enumerate(ims): I.paste(i, (j * W, k * (S + 12) + 12)); d.text((j * W + 2, k * (S + 12)), l + " " + ["stand-in", "now", "re-rigged", "re-rigged, limbs along"][j], fill=(255, 255, 0))
    I.save(out)
