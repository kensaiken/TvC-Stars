"""Rebuild NW4R BRRES dictionary (patricia tree) ids/left/right after renaming entries.
Entry: u16 id, u16 pad, u16 left, u16 right, s32 name off, s32 data off (offsets from group start)."""
import struct
def _name(r,g,e):
    no=struct.unpack_from('>i',r,e+8)[0]
    if no==0: return b''
    a=g+no;return bytes(r[a:r.index(b'\0',a)])
def _bit(n,i):
    c=i>>3;return (n[c]>>(i&7))&1 if c<len(n) else 0
def _cid(a,b):
    L=max(len(a),len(b))
    for i in range(L-1,-1,-1):
        x=(a[i] if i<len(a) else 0)^(b[i] if i<len(b) else 0)
        if x:
            for bt in range(7,-1,-1):
                if x>>bt&1: return (i<<3)|bt
    return 0xFFFF
def rebuild_group(r,g):
    n=struct.unpack_from('>I',r,g+4)[0];E=[g+8+16*k for k in range(n+1)]
    N=[b'']+[_name(r,g,E[k]) for k in range(1,n+1)]
    ID=[0xFFFF]+[0]*n;LT=[0]*(n+1);RT=[0]*(n+1)
    for k in range(1,n+1):
        nm=N[k];prev=0;cur=LT[0]
        while ID[cur]<ID[prev]:
            prev=cur;cur=RT[cur] if _bit(nm,ID[cur]) else LT[cur]
        i=_cid(nm,N[cur])
        prev=0;cur=LT[0];right=False
        while ID[cur]<ID[prev] and ID[cur]>i:
            prev=cur;right=bool(_bit(nm,ID[cur]));cur=RT[cur] if right else LT[cur]
        ID[k]=i
        if _bit(nm,i): LT[k],RT[k]=cur,k
        else: LT[k],RT[k]=k,cur
        if right: RT[prev]=k
        else: LT[prev]=k
    for k in range(n+1): struct.pack_into('>HHHH',r,E[k],ID[k],0,LT[k],RT[k])
def rebuild(raw):
    import brgrow
    r=bytearray(raw);gs=sorted(set(g for g,e,no,do in brgrow.groups(bytes(r))))
    ro=struct.unpack_from('>H',r,0xC)[0];gs=[ro+8]+[x for x in gs if x!=ro+8]
    for g in gs: rebuild_group(r,g)
    return bytes(r)
