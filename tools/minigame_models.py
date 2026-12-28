"""Lists the models (FORM files) of a game's mainfs outside the characters' own directories whose texture/part names
mention a character (c000.. Mario, c001 Luigi, c002 Peach, ...): minigame_models.py GAME(1|2|3)"""
import sys, re, os, struct, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpfs
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROM = {1: R + "/game/mp1/marioparty.n64.us.1.0.z64", 2: R + "/game/mp2/marioparty2.n64.us.1.0.z64", 3: R + "/testrun/marioparty3.n64.us.1.0.z64"}
def main(g):
    rom = open(ROM[g], "rb").read()
    for d, t in enumerate(mpfs.table(rom, mpfs.FS[g])):
        rows = []
        for f in range(len(mpfs.table(rom, t))):
            try: x = mpfs.read(rom, mpfs.FS[g], d, f)
            except Exception: continue
            if x[:4] != b"FORM": continue
            names = collections.Counter(m.group(0).decode() for m in re.finditer(rb"[cC]\d{3}", x))
            rows.append((f, len(x), dict(names.most_common(4))))
        if rows: print("%X:" % d, "; ".join("%X(%d)%s" % (f, n, "" if not c else str(c).replace("'", "").replace(" ", "")) for f, n, c in rows))
main(int(sys.argv[1]))
