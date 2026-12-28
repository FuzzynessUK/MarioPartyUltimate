# gen_pad_hooks.py: the hooks (src/us.toml's last block) that tell which players a board's events read the pads of
# (src/src/game/ultimate_online.cpp, mpu_board_pad), from the recompiled code: every halfword an event's function loads from
# the pads' lists, or, where it holds their address in a register, every halfword it loads at 0 from one.
import re, glob
REG = {n: i for i, n in enumerate('zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 t8 t9 k0 k1 gp sp fp ra'.split())}
PADS = (-0x6AE0, 0x5558, 0x1244)  # held, pressed, repeated
WANT = re.compile(r'^(MB1Ev_\w+|MBKettouExec|func_[0-9A-F]+_(w0[1-6]|w10|shared_board_000EAEA0|shared_board_000EE430|shared_board_000F09F4|shared_board_000F48B4)|func_(800DE4D0|800D7280|800E2AD0|800D9E50)_name_81)$')
out = []
for f in sorted(glob.glob('src/RecompiledFuncs/funcs_*.c')):
    s = open(f, errors='ignore').read()
    for m in re.finditer(r'RECOMP_FUNC void (\w+)\(.*?\n;\}', s, re.S):
        name, body = m.group(1), m.group(0)
        if not WANT.match(name): continue
        lines = [l.strip()[3:] for l in body.split('\n') if l.strip().startswith('// 0x')]
        reads = [re.match(r'(0x[0-9A-F]+): (?:lhu|lh) +\$(\w+), (-?0x[0-9A-F]+)\(\$(\w+)\)', l) for l in lines]
        made = any(re.search(r'addiu +\$\w+, \$\w+, (-0x6AE0|0x5558|0x1244)\b', l) for l in lines)
        seen = set()
        for r in reads:
            if not r or r.group(1) in seen: continue
            off = int(r.group(3), 16)
            if off in PADS or (made and off in (0, 2, 4, 6)):
                seen.add(r.group(1))
                out.append((name, r.group(1), off, REG[r.group(4)]))
text = '\n# --- Made by tools/gen_pad_hooks.py: which players a board\'s events read the pads of (online: golf or rollback) ---\n'
for name, at, off, reg in out:
    text += f'\n[[patches.hook]]\nfunc = "{name}"\nbefore_vram = {at}\ntext = "{{ void mpu_board_pad(uint8_t*, gpr); mpu_board_pad(rdram, ADD32(ctx->r{reg}, {off})); }}"\n'
p = 'src/us.toml'
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
mark = '# --- Made by tools/gen_pad_hooks.py'
if mark in s: s = s[:s.index(mark)].rstrip() + nl
open(p, 'w', encoding='utf-8', newline='').write(s.rstrip() + nl + text.replace('\n', nl))
print(len(out), 'reads in', len({o[0] for o in out}), 'functions')
for n in sorted({o[0] for o in out}): print(' ', n, sum(o[0] == n for o in out))
