# Annotated listing of an MP1 code range: tools/mipsdis.py <rom> <rom_start> <rom_end> <vram> [names...]
# Prints llvm-objdump's instructions with jal targets named from the decomp's symbol_addrs.txt.
import re, subprocess, sys, struct
rom, start, end, vram = sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3], 16), int(sys.argv[4], 16)
names = {}
for path in sys.argv[5:]:
    for line in open(path, encoding='utf-8', errors='ignore'):
        m = re.match(r'\s*(\w+)\s*=\s*0x([0-9A-Fa-f]+)', line)
        if m: names[int(m.group(2), 16)] = m.group(1)
d = open(rom, 'rb').read()[start:end]
for i in range(0, len(d) & ~3, 4):
    w, = struct.unpack('>I', d[i:i+4]); pc = vram + i
    op = w >> 26
    note = ''
    if op == 3:
        t = (pc & 0xF0000000) | ((w & 0x3FFFFFF) << 2); note = 'jal %s' % names.get(t, hex(t))
    elif op == 0xF:
        note = 'lui r%d,0x%04X' % ((w >> 16) & 31, w & 0xFFFF)
    elif op in (9, 0x23, 0x21, 0x25, 0x24, 0x20, 0x2B, 0x29, 0x28):
        nm = {9:'addiu',0x23:'lw',0x21:'lh',0x25:'lhu',0x24:'lbu',0x20:'lb',0x2B:'sw',0x29:'sh',0x28:'sb'}[op]
        imm = w & 0xFFFF; imm = imm - 0x10000 if imm & 0x8000 else imm
        note = '%s r%d, %d(r%d)' % (nm, (w >> 16) & 31, imm, (w >> 21) & 31)
    elif op == 0xD:
        note = 'ori r%d, r%d, 0x%X' % ((w >> 16) & 31, (w >> 21) & 31, w & 0xFFFF)
    elif w == 0x03E00008: note = 'jr ra'
    elif op == 0 and (w & 0x3F) == 0x25: note = 'or r%d, r%d, r%d' % ((w >> 11) & 31, (w >> 21) & 31, (w >> 16) & 31)
    elif op in (4, 5): note = ('beq' if op == 4 else 'bne') + ' r%d,r%d -> %X' % ((w >> 21) & 31, (w >> 16) & 31, pc + 4 + ((w & 0xFFFF) - (0x10000 if w & 0x8000 else 0)) * 4)
    elif op == 0xA or op == 0xB: note = 'slti r%d, r%d, %d' % ((w >> 16) & 31, (w >> 21) & 31, w & 0xFFFF)
    print('%08X %08X %s' % (pc, w, note))
