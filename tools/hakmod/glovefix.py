"""glovefix.py in.brres out.brres : give glove model the stick's bone chain; bind polys to tip; keep only yubi pose."""
import struct,sys
from mdl import mdls,group
def fix(raw):
    b=bytearray(raw)
    i=[x for x in mdls(b) if struct.unpack('>I',b[x+8:x+12])[0]==11][0]
    secs=struct.unpack('>14I',b[i+16:i+72])
    bones=dict(group(b,i+secs[1]))
    ren={'W2_dekopin':'B_001','W2_gu':'B_002','W2_par':'B_003','W2_yubi':'B_004'}
    ty={'B_001':0.114,'B_002':0.206,'B_003':0.189,'B_004':0.0}
    for old,new in ren.items():
        a=bones[old];no=struct.unpack('>i',b[a+8:a+12])[0];s=a+no
        assert b[s:s+len(old)]==old.encode(),old
        L=struct.unpack('>I',b[s-4:s])[0];assert L==len(old)
        b[s-4:s]=struct.pack('>I',len(new));b[s:s+len(old)]=new.encode()+b'\0'*(len(old)-len(new))
        struct.pack_into('>f',b,a+0x3c,ty[new])     # trans.y
        struct.pack_into('>I',b,a+0x14,0x11c)       # flags: has trans
    # NodeTree: chain B_000(idx1,m0) -> idx2(m2) -> idx3(m3) -> idx4(m4) -> idx5(m5)
    nt=dict(group(b,i+secs[0]))['NodeTree'];p=nt
    par={2:0,3:2,4:3,5:4}
    while b[p]!=1:
        assert b[p]==2
        bi=struct.unpack('>H',b[p+1:p+3])[0]
        if bi in par: struct.pack_into('>H',b,p+3,par[bi])
        p+=5
    # objects: bind to matrix 5 (tip)
    for n,a in group(b,i+secs[10]):
        assert struct.unpack('>i',b[a+8:a+12])[0]==0; struct.pack_into('>i',b,a+8,5)
    # DrawOpa/Xlu: keep only draws of bone 13 (yubi) and 9 (W_yubi)
    for n,a in group(b,i+secs[0]):
        if not n.startswith('Draw'): continue
        p=a;keep=[]
        while b[p]!=1:
            assert b[p]==4
            bone=struct.unpack('>H',b[p+5:p+7])[0]
            if bone in (13,9): keep.append(bytes(b[p:p+8]))
            p+=8
        blob=b''.join(keep)+b'\1';n=p+1-a
        b[a:a+n]=blob+b'\0'*(n-len(blob))
    return bytes(b)
if __name__=='__main__':
    open(sys.argv[2],'wb').write(fix(open(sys.argv[1],'rb').read()));print('ok')
