"""breftconv.py in out : JP REFT v9 -> EU v11 (texture header 0x20 -> 0x40)."""
import struct,sys
from breft import tab
def convert(b):
    T=tab(b);t=0x60
    first=T[0][1];out=bytearray(b[:first])
    for k,(name,off,sz,po) in enumerate(T):
        if k+1<len(T): assert T[k+1][1]==off+0x20+sz,(name,hex(off),sz,hex(T[k+1][1]))
        else: assert len(b)==off+0x20+sz,(len(b),off,sz)
        struct.pack_into('>I',out,po,len(out)-t)
        out+=b[off:off+0x14]+bytes.fromhex('00010100')+b'\0'*(0x40-0x18)+b[off+0x20:off+0x20+sz]
    out[4:8]=bytes.fromhex('feff000b')
    struct.pack_into('>I',out,8,len(out));struct.pack_into('>I',out,0x14,len(out)-0x18)
    return bytes(out)
if __name__=='__main__':
    open(sys.argv[2],'wb').write(convert(open(sys.argv[1],'rb').read()))
