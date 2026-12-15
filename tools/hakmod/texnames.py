import struct,sys,re
def texlist(raw):
    out=[];i=raw.find(b'TEX0')
    while i>=0:
        do=struct.unpack_from('>I',raw,i+0x10)[0];no=struct.unpack_from('>i',raw,i+0x14)[0]
        wh=struct.unpack_from('>I',raw,i+0x1c)[0];fmt=struct.unpack_from('>I',raw,i+0x20)[0]
        nm=raw[i+no:i+no+40].split(b'\0')[0].decode('latin1')
        out.append((nm,i,i+do,wh>>16,wh&0xffff,fmt));i=raw.find(b'TEX0',i+4)
    return out
