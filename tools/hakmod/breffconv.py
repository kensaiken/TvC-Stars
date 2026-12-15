"""breffconv.py in out : convert JP REFF v9 -> EU v11 (empirical rules learned from JP/EU pairs)."""
import struct,sys
from breff import table
def conv_effect(x):
    x=bytearray(x)
    jf=struct.unpack('>I',x[8:12])[0]
    if jf&0x80000000:
        ef=jf|(0x2000 if jf&0x100 else 0)|(0x1000 if jf&0x80 else 0)
        if ef&0x3000: x[0x15]=x[0x23]
    else:
        ef=jf&~0x180; x[0x23]=0
    struct.pack_into('>I',x,8,ef)
    return bytes(x)
def convert(b):
    b=bytearray(b)
    for name,off,sz in table(b):
        b[off:off+sz]=conv_effect(b[off:off+sz])
    b[4:8]=bytes.fromhex('feff000b')
    return bytes(b)
if __name__=='__main__':
    open(sys.argv[2],'wb').write(convert(open(sys.argv[1],'rb').read()))
