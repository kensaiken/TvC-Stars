import struct
from prs import compress as _compress
_memo={}
def compress(raw):   # the 5 colour files share most of their content
    raw=bytes(raw)
    if raw not in _memo: _memo[raw]=_compress(raw)
    return _memo[raw]
def pack(items, ident=0):
    """items: list of (name, raw bytes). Returns fpk bytes."""
    hdr = 0x10 + 0x30 * len(items); off = (hdr + 0x1f) & ~0x1f
    blobs = []; ents = b''
    for name, raw in items:
        c = compress(raw) if raw else b''
        ents += name.encode().ljust(0x20, b'\0') + struct.pack('>IIII', 0, off, len(c), len(raw))
        blobs.append((off, c)); off = (off + len(c) + 0x1f) & ~0x1f
    out = bytearray(off)
    out[:0x10] = struct.pack('>IIII', ident, len(items), 0x10, off); out[0x10:hdr] = ents
    for o, c in blobs: out[o:o + len(c)] = c
    return bytes(out)
