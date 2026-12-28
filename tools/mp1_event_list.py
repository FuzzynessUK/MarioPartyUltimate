"""Prints every event on Mario Party's eight boards: space, activation, how it runs, function, the scenes it opens and
its text numbers (research for engines/mp1's board events). Usage: mp1_event_list.py [board 0-7]"""
import sys, io, contextlib, struct, collections
sys.path.insert(0, __file__.rsplit('\\', 1)[0].rsplit('/', 1)[0])
sys.argv, only = [sys.argv[0]], (int(sys.argv[1]) if len(sys.argv) > 1 else None)
with contextlib.redirect_stdout(io.StringIO()):
    src = open(__file__.replace('mp1_event_list', 'gen_mp1_boards'), encoding='utf-8').read().split("\nlines = [")[0]
    exec(src)
N = {0x800587EC: 'scene', 0x800587BC: 'exit', 0x8004D844: 'nextchain', 0x8004D2A4: 'onto', 0x8003C218: 'arrows', 0x8004DBD4: 'text'}
def look(o, f, depth=0, seen=None):
    seen = seen if seen is not None else set()
    if f in seen or depth > 2: return []
    seen.add(f); out = []; reg = {0: 0}; pc = f
    W = lambda v: struct.unpack('>I', rom[v - o[2] + o[1]:v - o[2] + o[1] + 4])[0]
    end = None
    while pc - f < 0x2000:
        i = W(pc); op = i >> 26; s = i >> 21 & 31; t = i >> 16 & 31; m = i & 0xFFFF; sm = m - 65536 if m & 0x8000 else m
        def step(i):
            op = i >> 26; s = i >> 21 & 31; t = i >> 16 & 31; m = i & 0xFFFF; sm = m - 65536 if m & 0x8000 else m
            if op == 9: reg[t] = reg[s] + sm if reg.get(s) is not None else None
            elif op == 15: reg[t] = m << 16
            elif op == 13: reg[t] = reg[s] | m if reg.get(s) is not None else None
            elif op == 0 and (i & 63) in (0x21, 0x25) and t == 0: reg[i >> 11 & 31] = reg.get(s)
            elif op in (32, 33, 35, 36, 37): reg[t] = None
        if op == 3:
            step(W(pc + 4)); g = 0x80000000 | (i & 0x3FFFFFF) << 2
            a = [reg.get(k) for k in (4, 5, 6, 7)]
            fm = lambda x: '?' if x is None else (str(x) if -100 < x < 10 else hex(x))
            if g in N: out.append(N[g] + '(' + ','.join(map(fm, a[:3])) + ')')
            elif g >= o[2]: out += look(o, g, depth + 1, seen)
            elif g == 0x8006D7D8 and a[1] is not None: out.append('msg' + hex(a[1]))
            pc += 8
            for k in (2, 3, 4, 5, 6, 7): reg.pop(k, None)
            continue
        if i == 0x03E00008: break
        step(i); pc += 4
    return out
for b, o in enumerate(overlays()):
    if only is not None and b != only: continue
    sp, chains = spaces_of(69 + b)
    pl = {s: (c, ch.index(s)) for c, ch in reversed(list(enumerate(chains))) for s in ch}
    evs = ev.Overlay(rom, o[1], o[3], o[4], vb=o[2], chain_set=CHAIN_SET, arrows=ARROWS, walk_to=0).events(len(sp))
    g = collections.OrderedDict()
    for e in evs: g.setdefault((e['func'], e['act'], e['ex']), []).append(e['space'])
    print('=== %d %s ovl %X, %d spaces; types %s' % (b, NAMES[b], o[0], len(sp), dict(collections.Counter(x[0] for x in sp))))
    for (f, a, x), ss in sorted(g.items(), key=lambda q: (q[0][1], q[0][0])):
        print(' act%d ex%d %X @%s: %s' % (a, x, f, ' '.join('%d%s' % (s, '(%d:%d)t%d' % (pl[s] + (sp[s][0],)) if s in pl else '') for s in dict.fromkeys(ss)), ' '.join(look(o, f))[:260]))
