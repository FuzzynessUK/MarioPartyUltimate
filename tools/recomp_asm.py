"""recomp_asm.py FUNC... [-n lines]: a helper's function as its instructions, from RecompiledFuncs (run in engines/mpN)"""
import re, sys, glob
names = sys.argv[1:]
for f in glob.glob("RecompiledFuncs/funcs_*.c"):
    s = open(f, errors="ignore").read()
    for n in names:
        i = s.find("RECOMP_FUNC void %s(" % n)
        if i < 0: continue
        e = s.find("\n;}", i); b = s[i:e if e > 0 else None]; print("==", n, f); last = None
        for m in re.finditer(r"// 0x([0-9A-F]+): (.*)|^\s*(L_[0-9A-F]+):", b, re.M):
            t = m.group(3) + ":" if m.group(3) else m.group(1) + " " + re.sub(r"\s+", " ", m.group(2))
            if t != last: print("  " + t if not m.group(3) else t)
            last = t
