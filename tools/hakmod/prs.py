# TvC fpk compression: PRS-style LZ, control bits MSB-first, read lazily inline.
def decompress(c, usize=None, variant=0):
    o = bytearray(); i = 0; f = 0; n = 0
    def bit():
        nonlocal i, f, n
        if n == 0: f = c[i]; i += 1; n = 8
        n -= 1; return (f >> n) & 1
    while i < len(c) and (usize is None or len(o) < usize):
        if bit(): o.append(c[i]); i += 1; continue
        if not bit():                       # short: 2 size bits, 1-byte offset
            L = (bit() << 1 | bit()) + 2; off = c[i] - 256; i += 1
        else:                               # long: 16-bit word
            if variant in (0, 1): w = c[i] << 8 | c[i + 1]
            else: w = c[i + 1] << 8 | c[i]
            i += 2
            if variant in (0, 2): off = (w >> 3) - 0x2000; L = w & 7
            else: off = (w & 0x1fff) - 0x2000; L = w >> 13
            if L == 0:
                L = c[i] + 1; i += 1
                if L == 1: break            # end marker
            else: L += 2
        for _ in range(L): o.append(o[off] if -off <= len(o) else 0)
    return bytes(o), i

def compress(data):
    """Greedy PRS (MSB-first control bits). Short: len 2-5, dist 1-256; long: len 3-9 (or 1-256 via extra byte), dist 1-8192."""
    out = bytearray(); ctl_pos = -1; nbits = 0
    def put_bit(b):
        nonlocal ctl_pos, nbits
        if nbits == 0: ctl_pos = len(out); out.append(0); nbits = 8
        nbits -= 1
        if b: out[ctl_pos] |= 1 << nbits
    n = len(data); i = 0; head = {}
    def add(pos):
        if pos + 3 <= n: head.setdefault(data[pos:pos + 3], []).append(pos)
    while i < n:
        bl = 0; bd = 0
        if i + 3 <= n:
            for p in reversed(head.get(data[i:i + 3], [])[-64:]):
                d = i - p
                if d > 0x1fff: break
                L = 3; m = min(256, n - i)
                while L < m and data[p + L] == data[i + L]: L += 1
                if L > bl: bl, bd = L, d
                if L == m: break
        if bl < 3 and i >= 1:  # short 2-byte match
            for d in range(1, min(256, i) + 1):
                if data[i - d:i - d + 2] == data[i:i + 2] and i + 2 <= n: bl, bd = 2, d; break
        if bl >= 2 and bd <= 256 and bl <= 5:
            put_bit(0); put_bit(0); L = bl - 2; put_bit(L >> 1); put_bit(L & 1); out.append(256 - bd)
        elif bl >= 3:
            put_bit(0); put_bit(1); off = 0x2000 - bd
            if bl <= 9: w = off << 3 | (bl - 2); out += bytes([w >> 8, w & 255])
            else: w = off << 3; out += bytes([w >> 8, w & 255, bl - 1])
        else:
            put_bit(1); out.append(data[i]); bl = 1
        for k in range(bl): add(i + k)
        i += bl
    put_bit(0); put_bit(1); out += b'\0\0\0'
    return bytes(out)
