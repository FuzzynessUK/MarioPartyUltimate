"""Where each MP2 board event is stood on, as tools/mp2_events.ps1 wants it (board:space:act:chain:index)."""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpfs
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rom = open(os.path.join(ROOT, 'roms', 'marioparty2.us.z64'), 'rb').read()
def chains(b):
    d = mpfs.read(rom, 0x41DD30, 10, 0x40 + b)
    ns, nc, _, oc = struct.unpack('>4H', d[:8]); out = []
    for o in struct.unpack('>%dH' % nc, d[oc:oc + 2 * nc]):
        n, = struct.unpack('>H', d[oc + o:oc + o + 2]); out.append(struct.unpack('>%dH' % n, d[oc + o + 2:oc + o + 2 + 2 * n]))
    return out
for a in sys.argv[1:]:   # board:space:act
    b, s, act = map(int, a.split(':'))
    print(' '.join('%d:%d:%d:%d:%d' % (b, s, act, c, x.index(s)) for c, x in enumerate(chains(b)) if s in x) or a + ' on no chain')
