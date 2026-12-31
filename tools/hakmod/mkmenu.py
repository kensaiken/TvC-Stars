"""Hakushon textures on the EU character-select screen (menu/001: chrsel 1009/1015/1016/1022) for an EU slot code."""
import struct,os,sys
from PIL import Image
from fpk import entries
from prs import decompress
from fpkpack import pack
from texnames import texlist
import cmpr,art
from paths import EU,JP
EUF=EU
JPF=JP
def unpack(p):
    d,es=entries(p);return struct.unpack('>I',d[:4])[0],[(n,decompress(d[o:o+c])[0] if c else b'') for n,_,o,c,u in es]
def tex(raw,name):
    for t in texlist(raw):
        if t[0]==name: return t
def size(W,H,f): return W*H//2 if f in (0,8,14) else W*H if f in (1,2,9) else W*H*2 if f in (3,4,5) else W*H*4
def put(raw,name,data):
    if not tex(raw,name): print('  (no texture %s, skipped)'%name);return raw
    t=tex(raw,name);nm,i,o,W,H,f=t
    if len(data)!=size(W,H,f):   # placeholder too small (id 9 'ts2' select = 32x32): grow it from Ken's texture
        import brgrow;raw=brgrow.grow(raw,name,name.rsplit('_',1)[0]+'_gac');t=tex(raw,name)
    nm,i,o,W,H,f=t;assert len(data)==size(W,H,f),(name,len(data))
    return raw[:o]+data+raw[o+len(data):]
def name_img(jpname):
    """EU name_xxx is 128x128: series logo (red, top right), logo (left), name (bottom). JP is the same layout at 256."""
    im=jpname.resize((128,128),Image.LANCZOS);px=im.load()
    for y in range(100,128):
        for x in range(128): px[x,y]=(0,0,0,0)
    im.alpha_composite(art.img('menu_name'));return im
def build(code,outdir):
    _,J=unpack(JPF+'menu/001/0000.fpk');J=dict(J)
    j6=J['eft/menu/chrsel/1006.brres'];j4=J['eft/menu/chrsel/1004.brres']
    def raw_of(r,n):
        nm,i,o,W,H,f=tex(r,n);return r[o:o+size(W,H,f)],(W,H,f),o
    sel,selfmt,so=raw_of(j6,'select_hak');mof,_,_=raw_of(j6,'mof_hak');ico,_,_=raw_of(j4,'icon_hak')
    selim=cmpr.dec(j6,so,256,256)
    _,_,no=raw_of(j6,'name_hak');nim=name_img(cmpr.dec(j6,no,256,256))
    ident,E=unpack(EUF+'menu/001/0000.fpk');out=[]
    for n,r in E:
        if n=='menu/main/chrsel.seq' and code=='ts2':
            import chrselfix;r,ncp,nj=chrselfix.fix(r,code);print('  chrsel.seq: id 9 cases',ncp,nj)
        elif n=='eft/menu/chrsel/1022.brres':
            r=put(r,'select_%s'%code,sel);r=put(r,'mof_%s'%code,mof);r=put(r,'name_%s'%code,cmpr.enc(nim))
        elif n in ('eft/menu/chrsel/1015.brres','eft/menu/chrsel/1016.brres'):
            r=put(r,'icon_%s'%code,ico)
        elif n=='eft/menu/chrsel/1009.brres':
            r=put(r,'select_%s'%code,cmpr.enc(selim.resize((64,64),Image.LANCZOS)))
        out.append((n,r))
    od=outdir+'/fpack/menu/001/';os.makedirs(od,exist_ok=True)
    open(od+'0000.fpk','wb').write(pack(out,ident))
    print('  chrsel menu textures written')


def c8_tpl(t,im):
    """re-encode a 1-image C8 TPL in place (same size) from an RGBA image; palette RGB5A3."""
    from tpl import tplinfo
    from tex5 import rgba2c
    t=bytearray(t);(W,H,fmt,do,po),=tplinfo(t);assert fmt==9 and im.size==(W,H)
    n,_,pf,pd=struct.unpack_from('>HBBII',t,po)[0:4] if False else (struct.unpack_from('>H',t,po)[0],0,struct.unpack_from('>I',t,po+4)[0],struct.unpack_from('>I',t,po+8)[0])
    q=im.convert('RGBA').quantize(colors=min(n,256),method=Image.FASTOCTREE);pal=q.getpalette('RGBA') if hasattr(q,'getpalette') else None
    pal=q.palette.colors if hasattr(q.palette,'colors') else None
    cols=[None]*n
    for c,i in q.palette.colors.items():
        if i<n: cols[i]=c if len(c)==4 else c+(255,)
    for i in range(n): struct.pack_into('>H',t,pd+2*i,rgba2c(cols[i]) if cols[i] else 0)
    px=q.load();o=do
    for by in range(0,H,4):
        for bx in range(0,W,8):
            for y in range(4):
                for x in range(8): t[o]=px[bx+x,by+y] if bx+x<W and by+y<H else 0;o+=1
    return bytes(t)
def u8_replace(arc,name,data):
    from tpl import u8files
    a,b=u8files(arc)[name];assert len(data)==b,(name,len(data),b);return arc[:a]+data+arc[a+b:]
def u8_put(arc,items,like):
    """rebuild a U8 archive with items {name: data} replaced (any size) or added to the folder that holds file `like`."""
    root,hs,do=struct.unpack_from('>III',arc,4);n=struct.unpack_from('>I',arc,root+8)[0];st=root+n*12;N=[]
    for i in range(n):
        w,x,y=struct.unpack_from('>III',arc,root+i*12);o=st+(w&0xffffff);N.append([w>>24,arc[o:arc.index(b'\0',o)],x,y])
    new=[k for k in items if k.encode() not in [q[1] for q in N if not q[0]]];at=[q[1] for q in N].index(like.encode())
    # folder = innermost directory whose range covers `like`; its new files go last
    d=max(i for i,q in enumerate(N) if q[0] and i<at<q[3]);end=N[d][3]
    for i,q in enumerate(N):
        if q[0]:
            if q[3]>=end and i<=d: q[3]+=len(new)     # the folder and its parents
            elif i>=end: q[2]+=len(new)*(q[2]>=end);q[3]+=len(new)
    N[end:end]=[[0,k.encode(),None,0] for k in new]
    names=b'';off=[]
    for q in N: off.append(len(names));names+=q[1]+b'\0'
    hs=len(N)*12+len(names);do=(root+hs+31)&~31;tab=b'';data=b''
    for q,o in zip(N,off):
        if q[0]: x,y=q[2],q[3]
        else:
            k=q[1].decode();b=items[k] if k in items else arc[q[2]:q[2]+q[3]];data+=b'\0'*(-len(data)%32);x,y=do+len(data),len(b);data+=b
        tab+=struct.pack('>III',q[0]<<24|o,x,y)
    out=arc[:4]+struct.pack('>III',root,hs,do)+arc[16:root]+tab+names
    return out+b'\0'*(do-len(out))+data
def build_stg(code,outdir):
    import mkname
    from tpl import u8files
    _,J=unpack(JPF+'menu/007/0000.fpk');J=dict(J)
    jb=J['eft/menu/stgmove/1003.brres'];nm,i,o,W,H,f=tex(jb,'hak');jtex=jb[o:o+size(W,H,f)]
    ja=[r for n,r in J.items() if n.endswith('stgmove_2d.arc')][0];a,b=u8files(ja)['hak128.tpl'];j128=ja[a:a+b]
    name=mkname.render()
    for k in ('007','015','020','024'):
        ident,E=unpack(EUF+'menu/%s/0000.fpk'%k);out=[]
        for n,r in E:
            if n=='eft/menu/stgmove/1003.brres': r=put(r,code,jtex)
            elif n.endswith('stgmove_us_2d.arc') and '%s128.tpl'%code in u8files(r):
                r=u8_replace(r,'%s128.tpl'%code,j128)
                a,b=u8files(r)['name_%s.tpl'%code];r=u8_replace(r,'name_%s.tpl'%code,c8_tpl(r[a:a+b],name))
            out.append((n,r))
        od=outdir+'/fpack/menu/%s/'%k;os.makedirs(od,exist_ok=True);open(od+'0000.fpk','wb').write(pack(out,ident))
    print('  stage-map textures written')
def build_misc(code,outdir):
    """play-data (005) and ranking (018) screens: small face chr_<code> (C8 90x46) + English name."""
    import mkname
    from tpl import u8files,decode
    _,J=unpack(JPF+'menu/005/0000.fpk')
    ja=[r for n,r in J if n.endswith('playdata_2d.arc')][0];a,b=u8files(ja)['chr_hak.tpl'];jchr=ja[a:a+b];jim=decode(jchr).convert('RGBA')
    name=mkname.render()
    for k in ('005','018'):
        ident,E=unpack(EUF+'menu/%s/0000.fpk'%k);out=[]
        for n,r in E:
            if n.endswith('.arc'):
                # the slot's textures: another format on the ranking screen, missing on the play-data one (the game then keeps the
                # previous face, f_800A7474). Both are built like Ken's: C8 90x46 face, C8 256x32 name.
                F=u8files(r);a,b=F['chr_gac.tpl'];c=jchr if len(jchr)==b else c8_tpl(r[a:a+b],jim);a,b=F['name_gac.tpl']
                r=u8_put(r,{'chr_%s.tpl'%code:c,'name_%s.tpl'%code:c8_tpl(r[a:a+b],name)},'chr_gac.tpl')
            out.append((n,r))
        od=outdir+'/fpack/menu/%s/'%k;os.makedirs(od,exist_ok=True);open(od+'0000.fpk','wb').write(pack(out,ident))
    print('  play-data/ranking textures written')
