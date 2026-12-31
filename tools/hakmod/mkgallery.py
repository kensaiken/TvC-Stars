"""Gallery (menu/013 gallery.seq): list Hakushon (id 9, skipped by the EU script) and use his JP illustrations and film clip."""
import struct,os
from mkmenu import unpack
from fpkpack import pack
from paths import EU,JP
def fix(s,code='ts2'):
    s=bytearray(s);W=lambda a:struct.unpack_from('>I',s,a)[0]
    # the list = unlock flags 0x22 + id - 1; the script skips ids 9, 25 and 31. Repeat 31 instead of 9.
    skip=[a for a in range(8,len(s)-16,4) if W(a)==0x0402033f and W(a+4)==0x2a and W(a+8)==0x01330000];assert len(skip)==1,skip
    struct.pack_into('>I',s,skip[0]+4,0x40)
    # 'switch (char id)' blocks: list every run, and where id 9 is missing turn the unused id 31 case into it (does what Ken's does)
    var=0x7fffff4b;runs=[];cur=[]
    for a in range(0,len(s)-16,4):
        if W(a)==0x47020000 and W(a+8)==var:
            i=W(a+12)
            if cur and i<=cur[-1][1]: runs.append(cur);cur=[]
            cur.append((a,i))
    runs.append(cur);n=0
    for r in runs:
        d={i:a for a,i in r}
        if 9 in d or not {1,8,10,31}<=set(d): continue
        a1,a31=d[1],d[31];b1,e1=a1+16,W(a1+4);b31,e31=a31+16,W(a31+4);body=bytes(s[b1:e1]);assert e1>b1
        if e31>b31 and e31-b31>=len(body): s[b31:b31+len(body)]=body.replace(b'chr/gac',b'chr/'+code.encode())
        else:
            assert b'gac' not in body,hex(a1);struct.pack_into('>II',s,b31,0x01320000,b1)
        struct.pack_into('>I',s,a31+12,9);n+=1
    # his name: the EU text is a placeholder ('...2'). New text block at the end, and both text tables point to it
    import endtxt
    t=bytes.fromhex('f200e500f4005800');h=[a for a in range(0,len(s)-64,4) if s[a:a+4]==b'\x06\x11\x06\x20' and s[a+0x18:a+0x20]==t];assert len(h)==1,h
    old=h[0]-32;ref=[a for a in range(0,len(s)-3,4) if W(a)==old];assert len(ref)==2,ref
    w=[endtxt.R[c] for c in 'Hakushon Daimao'];s+=b'\0'*(-len(s)%16);n0=len(s);[struct.pack_into('>I',s,a,n0) for a in ref]
    s+=s[old:old+32]+bytes.fromhex('06110620')+struct.pack('<HHHH',1,0x38+2*len(w),2*len(w),0)+bytes.fromhex('3800')+b'\0'*10+struct.pack('<%dH'%len(w),*w)+b'\0\0'
    s+=b'\0'*(-len(s)%16)
    return bytes(s),n
def build(code,outdir):
    def w(rel,items,ident):
        p=os.path.join(outdir,'fpack',rel);os.makedirs(os.path.dirname(p),exist_ok=True);open(p,'wb').write(pack(items,ident))
    ident,E=unpack(EU+'menu/013/0000.fpk');out=[]
    for n,r in E:
        if n.endswith('gallery.seq'): r,k=fix(r,code);print('  gallery.seq: id 9 cases',k)
        out.append((n,r))
    w('menu/013/0000.fpk',out,ident)
    for rel in ['chr2d/%s/big/000'+str(i)+'.fpk' for i in range(4)]+['chr2d/%s/small/0000.fpk','movie/%s/0000.fpk']:
        ident,J=unpack(JP+'gallary/'+rel%'hak');w('gallary/'+rel%code,[(n.replace('/hak/','/%s/'%code),r) for n,r in J],ident)
