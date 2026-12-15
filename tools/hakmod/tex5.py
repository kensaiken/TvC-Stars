"""RGB5A3 (fmt 5) TEX0 decode/encode inside brtex."""
import struct
from PIL import Image
def texs(raw):
    out=[];i=raw.find(b'TEX0')
    while i>=0:
        do=struct.unpack_from('>I',raw,i+0x10)[0];wh=struct.unpack_from('>I',raw,i+0x1c)[0];fmt=struct.unpack_from('>I',raw,i+0x20)[0]
        out.append((i,i+do,wh>>16,wh&0xffff,fmt));i=raw.find(b'TEX0',i+4)
    return out
def c2rgba(v):
    if v&0x8000: return (((v>>10)&31)*255//31,((v>>5)&31)*255//31,(v&31)*255//31,255)
    return (((v>>8)&15)*17,((v>>4)&15)*17,(v&15)*17,((v>>12)&7)*255//7)
def rgba2c(c):
    r,g,b,a=c
    if a>=0xe0: return 0x8000|((r>>3)<<10)|((g>>3)<<5)|(b>>3)
    return ((a>>5)<<12)|((r>>4)<<8)|((g>>4)<<4)|(b>>4)
def dec(raw,k=0):
    _,o,W,H,fmt=texs(raw)[k];assert fmt==5
    im=Image.new('RGBA',(W,H));px=im.load()
    for by in range(0,H,4):
        for bx in range(0,W,4):
            for y in range(4):
                for x in range(4):
                    px[bx+x,by+y]=c2rgba(struct.unpack_from('>H',raw,o)[0]);o+=2
    return im
def enc(raw,im,k=0):
    raw=bytearray(raw);_,o,W,H,fmt=texs(raw)[k];assert fmt==5 and im.size==(W,H)
    px=im.convert('RGBA').load()
    for by in range(0,H,4):
        for bx in range(0,W,4):
            for y in range(4):
                for x in range(4):
                    struct.pack_into('>H',raw,o,rgba2c(px[bx+x,by+y]));o+=2
    return bytes(raw)
