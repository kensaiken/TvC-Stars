"""GX CMPR (DXT1, 8x8 tiles of 2x2 4x4-blocks, big-endian) decode / simple encode."""
import struct
from PIL import Image
def _565(v): return ((v>>11&31)*255//31,(v>>5&63)*255//63,(v&31)*255//31)
def dec(raw,o,W,H):
    im=Image.new('RGBA',(W,H));px=im.load()
    for ty in range(0,H,8):
        for tx in range(0,W,8):
            for sb in range(4):
                c0,c1,bits=struct.unpack_from('>HHI',raw,o);o+=8
                a,b=_565(c0),_565(c1)
                if c0>c1: P=[a+(255,),b+(255,),tuple((2*x+y)//3 for x,y in zip(a,b))+(255,),tuple((x+2*y)//3 for x,y in zip(a,b))+(255,)]
                else: P=[a+(255,),b+(255,),tuple((x+y)//2 for x,y in zip(a,b))+(255,),(0,0,0,0)]
                bx=tx+(sb&1)*4;by=ty+(sb>>1)*4
                for i in range(16):
                    x,y=bx+i%4,by+i//4
                    if x<W and y<H: px[x,y]=P[(bits>>(30-2*i))&3]
    return im
def _to565(c): return ((c[0]>>3)<<11)|((c[1]>>2)<<5)|(c[2]>>3)
def enc(im):
    im=im.convert('RGBA');W,H=im.size;px=im.load();out=bytearray()
    for ty in range(0,H,8):
        for tx in range(0,W,8):
            for sb in range(4):
                bx=tx+(sb&1)*4;by=ty+(sb>>1)*4
                pts=[px[min(bx+i%4,W-1),min(by+i//4,H-1)] for i in range(16)]
                op=[p for p in pts if p[3]>=128];trans=len(op)<16
                if not op: out+=struct.pack('>HHI',0,0xffff,0xffffffff);continue
                # endpoints: extremes along luminance-ish axis
                lum=lambda p:p[0]*3+p[1]*6+p[2]
                lo=min(op,key=lum);hi=max(op,key=lum)
                c0,c1=_to565(hi),_to565(lo)
                if trans:
                    if c0>c1: c0,c1=c1,c0
                elif c0<c1: c0,c1=c1,c0
                elif c0==c1:
                    if c0>0: c1=c0-1
                    else: c0=1
                a,b=_565(c0),_565(c1)
                if c0>c1: P=[a,b,tuple((2*x+y)//3 for x,y in zip(a,b)),tuple((x+2*y)//3 for x,y in zip(a,b))]
                else: P=[a,b,tuple((x+y)//2 for x,y in zip(a,b))]
                bits=0
                for i,p in enumerate(pts):
                    if p[3]<128 and c0<=c1: k=3
                    else: k=min(range(len(P)),key=lambda j:sum((p[q]-P[j][q])**2 for q in range(3)))
                    bits|=k<<(30-2*i)
                out+=struct.pack('>HHI',c0,c1,bits)
    return bytes(out)
