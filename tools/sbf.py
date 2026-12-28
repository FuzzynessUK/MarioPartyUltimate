"""Sound effect banks (SBF0) of Mario Party 2 and 3: Bank(rom bytes, offset): sounds (rate, adpcm bytes), fx scripts"""
import struct, glob, os
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROM = {1: glob.glob(R + "/game/mp1/*.z64")[0], 2: R + "/game/mp2/marioparty2.n64.us.1.0.z64", 3: R + "/testrun/marioparty3.n64.us.1.0.z64"}
class Bank:
    def __init__(s, r, B):
        s.r, s.B = r, B; U = lambda o: struct.unpack_from(">I", r, B + o)[0]
        n, ctl, size, _, waves, wsize, nfx, fx, fxsize = [U(0x44 + 4 * i) for i in range(9)]
        s.sounds = []
        for i in range(n):
            env, rate, w, vol = struct.unpack_from(">4I", r, B + ctl + 16 * i)
            base, ln = struct.unpack_from(">II", r, B + ctl + w); s.sounds.append((rate, r[B + waves + base:B + waves + base + ln]))
        s.fxat = B + fx; s.t = [U(fx + 4 * i) for i in range(nfx)]
    def fx_sounds(s, i):
        """sound numbers effect i's parts set (opcode 0x93), scripts walked roughly: the first 0x93 of each part"""
        o = s.t[i]
        if not o: return []
        q = s.fxat + o; k = s.r[q]; out = []
        for p in range(min(k, 16)):
            a = struct.unpack_from(">I", s.r, q + 12 + 4 * p)[0] if p == 0 else None
            if a is None: break
            x = s.r[s.fxat + a:s.fxat + a + 40]
            j = x.find(b"\x93")
            if 0 <= j < 12: out.append(struct.unpack_from(">H", x, j + 1)[0])
        return out
