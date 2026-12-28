"""Mario Party 2 board events, read from MP2's board overlay: which space has which event, and for the path
events (chain merges, junctions) the chains they send the player on and the arrow targets they show.
Usage: mp2_board_events.py <mp2 rom> <overlay rom start hex> <data rom start hex> <data rom end hex>
       <event table vram hex> [<event table vram hex>...]"""
import struct, sys

VB = 0x80102800
rom = None; rs = 0
def r(v): return v - VB + rs
def h(v): return struct.unpack('>h', rom[r(v):r(v) + 2])[0]
def w(v): return struct.unpack('>I', rom[r(v):r(v) + 4])[0]
CHAIN_SET = 0x8005734C   # MP2's (player, chain, index): MP3's MBMoveNextMasuSet
ARROWS = 0x80041A74
WALK_TO = 0x80056C30     # MP2's (player, 8, space): MP3's func_800ED20C_shared_board, walk to a spot      # MP2's arrow window (player, spaces): MP3's func_800D76A0_shared_board

def scan(f):
    regs = {0: 0}; chains = []; arrows = []; calls = []
    pc = f; end = None
    while end is None or pc <= end:
        ins = w(pc); op = ins >> 26; rs_ = (ins >> 21) & 31; rt = (ins >> 16) & 31; imm = ins & 0xFFFF
        simm = imm - 0x10000 if imm & 0x8000 else imm
        if op == 0xF: regs[rt] = imm << 16
        elif op == 9: regs[rt] = (regs[rs_] + simm) & 0xFFFFFFFF if regs.get(rs_) is not None else None
        elif op == 0xD: regs[rt] = (regs[rs_] | imm) if regs.get(rs_) is not None else None
        elif op == 3:
            tgt = (pc & 0xF0000000) | ((ins & 0x3FFFFFF) << 2)
            # the delay slot sets an argument too
            d = w(pc + 4); dop = d >> 26; drt = (d >> 16) & 31; dimm = d & 0xFFFF; drs = (d >> 21) & 31
            dsimm = dimm - 0x10000 if dimm & 0x8000 else dimm
            saved = dict(regs)
            if dop == 9: saved[drt] = (saved[drs] + dsimm) & 0xFFFFFFFF if saved.get(drs) is not None else None
            calls.append(tgt)
            if tgt == CHAIN_SET:
                a1 = saved.get(5); a2 = saved.get(6)
                chains.append(a1 if a1 is None or a1 < 0x80000000 else a1 - 0x100000000)
                scan.index = a2
            if tgt == ARROWS: arrows.append(saved.get(5))
            a0 = saved.get(4)
            if a0 is not None and scan.dv0 <= a0 < scan.dv1 - 12:
                p0 = w(a0)
                if scan.dv0 <= p0 < scan.dv1:
                    lst = arrowlist(p0)
                    c0, c1 = h(a0 + 8), h(a0 + 10)
                    if 2 <= len(lst) <= 3 and all(0 <= x < scan.nspaces for x in lst) and 0 <= c0 < 64 and 0 <= c1 < 64:
                        scan.structs.append((lst, [c0, c1]))
            if tgt == WALK_TO and saved.get(6) is not None and saved.get(6) < 0x8000: scan.walks.append(saved.get(6))
        elif op == 2:  # j: a chain set's branches jump over each other
            pass
        elif ins == 0x03E00008: end = pc + 4
        # moves (or rd, rs, r0 / addu rd, rs, r0) keep a constant
        if op == 0 and (ins & 0x3F) in (0x21, 0x25) and rt == 0:
            rd = (ins >> 11) & 31; regs[rd] = regs.get(rs_)
        # a branch's delay slot that loads a5 for a chain set: both values are in the code, in order
        pc += 4
        if pc - f > 0x2000: break
    # a5 constants loaded right before the chain set call (both arms of an if)
    consts = []
    pc = f
    while pc < (end or f):
        ins = w(pc)
        if ins >> 26 == 9 and (ins >> 21) & 31 == 0 and (ins >> 16) & 31 == 5:
            consts.append(ins & 0xFFFF if not ins & 0x8000 else (ins & 0xFFFF) - 0x10000)
        pc += 4
    return chains, arrows, consts, calls

def arrowlist(v):
    out = []
    while len(out) < 8:
        s = h(v + 2 * len(out))
        if s < 0: break
        out.append(s)
    return out

class Overlay:
    """An MP2 board overlay (vram 0x80102800): its event tables, found in its data as runs of {s16 space, s16 0,
    event list*}, each list {s16 activation, s16 execution, fn*} up to a 0 fn."""
    def __init__(self, rom_, ors, ds, de, vb=0x80102800, chain_set=0x8005734C, arrows=0x80041A74, walk_to=0x80056C30):
        self.rom, self.rs, self.ds, self.de = rom_, ors, ds, de
        self.vb, self.chain_set, self.arrows, self.walk_to = vb, chain_set, arrows, walk_to
    def events(self, nspaces, nchains=64):
        global rom, rs, VB, CHAIN_SET, ARROWS, WALK_TO
        rom, rs = self.rom, self.rs
        VB, CHAIN_SET, ARROWS, WALK_TO = self.vb, self.chain_set, self.arrows, self.walk_to
        dv0 = VB + self.ds - self.rs; dv1 = VB + self.de - self.rs
        out = []; seen = set()
        for v in range(dv0, dv1 - 8, 4):
            sp = h(v); pad = h(v + 2); lst = w(v + 4)
            if not (0 <= sp < nspaces and pad == 0 and dv0 <= lst < dv1): continue
            e = lst; ok = False; fl = []
            while dv0 <= e < dv1 and len(fl) < 6:
                act, ex, f = h(e), h(e + 2), w(e + 4)
                if f == 0: ok = bool(fl); break
                if not (VB <= f < dv0 and 0 <= act < 8 and 0 <= ex < 8): break
                fl.append((act, ex, f)); e += 8
            if not ok or (v, sp) in seen: continue
            seen.add((v, sp))
            for act, ex, f in fl:
                scan.index = None; scan.walks = []; scan.structs = []; scan.dv0, scan.dv1, scan.nspaces = dv0, dv1, nspaces
                chains, arrows, consts, calls = scan(f)
                out.append({'space': sp, 'act': act, 'ex': ex, 'func': f, 'chains': chains if CHAIN_SET in calls else [],
                            'struct': scan.structs[0] if scan.structs else None,
                            'index': scan.index, 'walks': list(scan.walks), 'calls': calls, 'arrows': [x for a in arrows if a for x in arrowlist(a)][:3] if arrows else []})
        return out

if __name__ == '__main__':
    rom = open(sys.argv[1], 'rb').read()
    rs, ds, de = (int(x, 16) for x in sys.argv[2:5])
    for e in Overlay(rom, rs, ds, de).events(int(sys.argv[5]) if len(sys.argv) > 5 else 200):
        print(e)
