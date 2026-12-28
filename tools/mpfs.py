"""Mario Party 1/2/3 mainfs + MP3 strings reader (same table format). LZ (type 1) decoder after decode.c."""
import struct
FS = {1: 0x31C7E0, 2: 0x41DD30, 3: 0x557E20}

def lz(src, size):
    out = bytearray(); win = bytearray(1024); wp = 958; i = 0; flag = 0
    while len(out) < size:
        flag >>= 1
        if not (flag & 0x100):
            flag = 0xFF00 | src[i]; i += 1
        if flag & 1:
            c = src[i]; i += 1; out.append(c); win[wp] = c; wp = (wp + 1) & 0x3FF
        else:
            b1 = src[i]; b2 = src[i + 1]; i += 2
            pos = b1 | ((b2 & 0xC0) << 2); ln = (b2 & 0x3F) + 3
            for k in range(ln):
                c = win[(pos + k) & 0x3FF]; out.append(c); win[wp] = c; wp = (wp + 1) & 0x3FF
                if len(out) >= size: break
    return bytes(out)

def slide(src, size):
    """Types 2-4 (decode.c HuDecodeSlide / HuDecodeFslide): skip 4 bytes, then 32-bit code words, 1 = literal byte,
    0 = 12-bit distance back + 4-bit count (0: next byte + 0x12)."""
    out = bytearray(); i = 4; bits = 0; word = 0
    while len(out) < size:
        if bits == 0:
            word = int.from_bytes(src[i:i + 4], 'big'); i += 4; bits = 32
        if word & 0x80000000:
            out.append(src[i]); i += 1
        else:
            b = (src[i] << 8) | src[i + 1]; i += 2
            back = b & 0xFFF; count = b >> 12
            if count == 0:
                count = src[i] + 0x12; i += 1
            else:
                count += 2
            p = len(out) - back
            for k in range(count):
                out.append(out[p - 1 + k] if p - 1 + k >= 0 else 0)
        word = (word << 1) & 0xFFFFFFFF; bits -= 1
    return bytes(out[:size])

def table(rom, off):
    n = struct.unpack('>I', rom[off:off + 4])[0]
    return [off + x for x in struct.unpack('>%dI' % n, rom[off + 4:off + 4 + 4 * n])]

def read(rom, fsoff, d, f):
    dirs = table(rom, fsoff); files = table(rom, dirs[d]); fo = files[f]
    size, ct = struct.unpack('>II', rom[fo:fo + 8])
    if ct == 0: return rom[fo + 8:fo + 8 + size]
    if ct == 1: return lz(rom[fo + 8:fo + 8 + size + 0x1000], size)
    if ct in (2, 3, 4): return slide(rom[fo + 8:fo + 8 + size * 2 + 0x1000], size)
    raise ValueError('comp type %d' % ct)
