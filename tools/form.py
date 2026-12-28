"""Prints a model file's parts: form.py GAME DIR FILE [-v] ; as a module: load(game, dir, file) -> dict"""
import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpfs
from minigame_roms import ROM
_c = {}
def data(g, d, f):
    if g not in _c: _c[g] = open(ROM[g], "rb").read()
    return mpfs.read(_c[g], mpfs.FS[g], d, f)
def chunks(x):
    at = 12; out = []
    while at + 8 <= len(x):
        t = x[at:at + 4]
        if not all(48 <= c <= 90 for c in t):
            at += 1; continue
        n = struct.unpack(">I", x[at + 4:at + 8])[0]
        out.append((t.decode(), n, at + 8)); at += 8 + n
    return out
def strings(x):
    for t, n, a in chunks(x):
        if t == "STRG":
            return x[a:a + n]
def names(x):
    s = strings(x)
    if not s: return []
    n = struct.unpack(">H", s[:2])[0]
    lens = list(s[2:2 + n]) if 2 + n <= len(s) else []
    at = 2 + n; out = []
    for l in lens: out.append(s[at:at + l].decode("latin1")); at += l
    return out
if __name__ == "__main__":
    g, d, f = int(sys.argv[1]), int(sys.argv[2], 16), int(sys.argv[3], 16)
    x = data(g, d, f); print(len(x), [(t, n) for t, n, _ in chunks(x)]); print(strings(x)[:int(sys.argv[4]) if len(sys.argv) > 4 else 900])
