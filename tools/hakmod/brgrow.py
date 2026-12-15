"""grow a brres texture: point texture <name> at a copy of texture <tmpl>'s TEX0 block (same size/format), appended at the end."""
import struct,sys
from texnames import texlist
def groups(r):
    ro=struct.unpack_from('>H',r,0xC)[0];assert r[ro:ro+4]==b'root'
    g0=ro+8;out=[]
    def walk(g):
        n=struct.unpack_from('>I',r,g+4)[0]
        for k in range(1,n+1):
            e=g+8+16*k;no,do=struct.unpack_from('>ii',r,e+8);out.append((g,e,g+no,g+do))
    walk(g0)
    for g,e,no,do in list(out): 
        if r[do:do+4]!=b'TEX0' and r[do:do+4] not in (b'MDL0',b'PLT0',b'CHR0',b'SRT0',b'CLR0',b'PAT0',b'VIS0',b'SHP0',b'SCN0'): walk(do)
    return out
def grow(raw,name,tmpl):
    r=bytearray(raw);T={t[0]:t for t in texlist(r)};a=T[name];b=T[tmpl]
    sz=struct.unpack_from('>I',r,b[1]+4)[0];blk=bytes(r[b[1]:b[1]+sz])
    while len(r)%32: r.append(0)
    np_=len(r);r+=blk
    namepos=a[1]+struct.unpack_from('>i',r,a[1]+0x14)[0]
    struct.pack_into('>i',r,np_+0x0C,-np_);struct.pack_into('>i',r,np_+0x14,namepos-np_)
    hit=0
    for g,e,no,do in groups(r):
        if do==a[1]: struct.pack_into('>i',r,e+12,np_-g);hit+=1
    assert hit==1,hit
    struct.pack_into('>I',r,8,len(r))
    # the old block keeps its TEX0 magic: rename it so texlist() finds only the new one
    r[a[1]:a[1]+4]=b'TEXx'
    return bytes(r)
