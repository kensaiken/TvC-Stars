"""HUD face/name textures for Hakushon in an EU gauge_chr/<code>.arc (in-place, same formats/sizes)."""
import struct,os
from PIL import Image,ImageOps
from tpl import u8files,tplinfo,decode
from tex5 import rgba2c
from fpk import entries
from prs import decompress
from fpkpack import pack
from paths import EU,JP
import art
EUG=EU+'game/gauge/us/gauge_chr/'
HERE=os.path.dirname(os.path.abspath(__file__))
def c565(c): r,g,b=c[:3];return ((r>>3)<<11)|((g>>2)<<5)|(b>>3)
def u565(v): return ((v>>11)*255//31,((v>>5)&63)*255//63,(v&31)*255//31)
def enc_cmpr(im,W,H):
    px=im.load();out=bytearray()
    for by in range(0,H,8):
        for bx in range(0,W,8):
            for sy in (0,4):
                for sx in (0,4):
                    P=[];T=[]
                    for y in range(4):
                        for x in range(4):
                            X,Y=bx+sx+x,by+sy+y;c=px[X,Y] if X<W and Y<H else (0,0,0,0);P.append(c);T.append(c[3]<128)
                    op=[c for c,t in zip(P,T) if not t]
                    if not op: out+=struct.pack('>HHI',0,0xffff,0xffffffff);continue
                    lum=lambda c:c[0]*3+c[1]*6+c[2]
                    lo=min(op,key=lum);hi=max(op,key=lum);a,b=c565(hi),c565(lo)
                    trans=any(T)
                    if trans:
                        if a>b: a,b=b,a
                        ca,cb=u565(a),u565(b);pal=[ca,cb,tuple((x+y)//2 for x,y in zip(ca,cb))]
                    else:
                        if a==b: b=a-1 if a else 1;a,b=max(a,b),min(a,b)
                        if a<b: a,b=b,a
                        ca,cb=u565(a),u565(b);pal=[ca,cb,tuple((2*x+y)//3 for x,y in zip(ca,cb)),tuple((x+2*y)//3 for x,y in zip(ca,cb))]
                    bits=0
                    for i,(c,t) in enumerate(zip(P,T)):
                        if t: v=3
                        else: v=min(range(len(pal)),key=lambda k:sum((p-q)**2 for p,q in zip(pal[k],c[:3])))
                        bits|=v<<(30-2*i)
                    out+=struct.pack('>HHI',a,b,bits)
    return bytes(out)
def name_img(W,H,text='HAKUSHON DAIMAO'):
    return art.img('gauge_name_%dx%d'%(W,H))
def enc_ci8(t,im):
    t=bytearray(t);W,H,fmt,o,po=tplinfo(t)[0];cnt,_,_,pf,pd=struct.unpack_from('>HBBII',t,po)
    q=im.quantize(colors=cnt-1,method=Image.Quantize.FASTOCTREE);src=im.load();qi=q.load()
    import collections;acc=collections.defaultdict(lambda:[0]*5)
    for y in range(H):
        for x in range(W):
            c=src[x,y]
            if c[3]==0: continue
            s=acc[qi[x,y]];[s.__setitem__(j,s[j]+c[j]) for j in range(4)];s[4]+=1
    keys=sorted(acc);idx={k:i+1 for i,k in enumerate(keys)};pal=[(0,0,0,0)]+[tuple(v//acc[k][4] for v in acc[k][:4]) for k in keys]
    for i in range(cnt): struct.pack_into('>H',t,pd+2*i,rgba2c(pal[i]) if i<len(pal) else 0)
    for by in range(0,H,4):
        for bx in range(0,W,8):
            for y in range(4):
                for x in range(8):
                    X,Y=bx+x,by+y;v=idx[qi[X,Y]] if X<W and Y<H and src[X,Y][3]>0 else 0
                    t[o]=v;o+=1
    return bytes(t)
def build(code,outdir):
    src=code if os.path.exists(EUG+code+'.fpk') else 'gac'   # id 9 'ts2' has no HUD file on the disc: clone Ken's, renamed
    d,es=entries(EUG+src+'.fpk');n0,_,o0,c0,u0=es[0];arc=bytearray(decompress(d[o0:o0+c0])[0])
    if src!=code:
        n0=n0.replace(src+'.arc',code+'.arc');F0=u8files(bytes(arc))
        for nm,(a,b) in F0.items():
            if nm.endswith('.brlyt'): arc[a:a+b]=bytes(arc[a:a+b]).replace(src.encode(),code.encode())
        # U8 string table sits between the node table and the first file
        first=min(a for a,b in F0.values());st=bytes(arc[:first])
        i=st.find(b'face_'+src.encode());arc[i-0x100 if i>0x100 else 0:first]=bytes(arc[i-0x100 if i>0x100 else 0:first]).replace(('_'+src).encode(),('_'+code).encode())
    jd,je=entries(JP+'game/0000.fpk')
    J=[decompress(jd[o:o+c])[0] for n,_,o,c,u in je if n=='game/gauge/gauge_2d.arc'][0];JF=u8files(J)
    a,b=JF['face_hak.tpl'];face=decode(J[a:a+b]).convert('RGBA')
    F=u8files(bytes(arc))
    for nm,(a,b) in F.items():
        if not nm.endswith('.tpl'): continue
        t=bytes(arc[a:a+b]);W,H,fmt,o,po=tplinfo(t)[0]
        if nm.startswith('face'):
            sub='sita' in nm
            src=face
            if sub: src=src.resize((int(src.size[0]*H/src.size[1]),H),Image.LANCZOS)
            canvas=Image.new('RGBA',(W,H),(0,0,0,0))
            fx=src.resize((W,int(src.size[1]*W/src.size[0])),Image.LANCZOS) if not sub else src
            canvas.alpha_composite(fx,((W-fx.size[0])//2,H-fx.size[1]) if fx.size[1]<=H else (0,0)) if fx.size[1]<=H else canvas.alpha_composite(fx.crop((0,fx.size[1]-H,fx.size[0],fx.size[1])) if fx.size[0]==W else fx,(0,0))
            if nm.endswith('_r.tpl'): canvas=ImageOps.mirror(canvas)
            assert fmt==14;data=enc_cmpr(canvas,W,H);arc[a+o:a+o+len(data)]=data
        elif nm.startswith('Name'):
            assert fmt==9;nt=enc_ci8(t,name_img(W,H));arc[a:a+b]=nt
    od=outdir+'/fpack/game/gauge/us/gauge_chr/';os.makedirs(od,exist_ok=True)
    open(od+code+'.fpk','wb').write(pack([(n0,bytes(arc))],struct.unpack('>I',d[:4])[0]));print('  HUD face + name written')
    return bytes(arc)
def fix_gauge_seq(r,code):
    """game/gauge/0000.seq: 4 chains 'if id==N load gauge_chr/<name>.arc' have no id 9 case. Append one per chain
    (a copy of the id 1 case with <code>.arc) and point the last case's 'not equal' branch to it."""
    W=list(struct.unpack('>%dI'%(len(r)//4),r[:len(r)//4*4]));tail=r[len(W)*4:]
    case=[i for i in range(len(W)-3) if W[i]==0x0402033f and W[i+2]==0x01340000 and b'gauge_chr/' in r[(i+4)*4:(i+4)*4+40]]
    first=[i for i in case if W[i+1]==1];last=[i for i in case if W[i+1]==30];assert len(first)==len(last)==4
    W+=[0]*8
    for a,b in zip(first,last):
        body=W[a+4:a+20];bb=bytearray(struct.pack('>16I',*body));j=bb.find(b'gauge_chr/gac.arc');assert j>0
        bb[j+10:j+13]=code.encode();body=list(struct.unpack('>16I',bytes(bb)))
        N=len(W)*4;W+=[0x0402033f,9,0x01340000,W[b+3]]+body;W[b+3]=N
    return struct.pack('>%dI'%len(W),*W)+tail
def build_gauge_seq(code,outdir):
    G=EU+'game/0000.fpk'
    d,es=entries(G);items=[]
    for n,a,o,c,u in es:
        r=decompress(d[o:o+c])[0] if c!=u else d[o:o+c]
        if n=='game/gauge/0000.seq': r=fix_gauge_seq(r,code);print('  gauge seq: id 9 cases added')
        items.append((n,r))
    od=outdir+'/fpack/game/';os.makedirs(od,exist_ok=True)
    open(od+'0000.fpk','wb').write(pack(items,struct.unpack('>I',d[:4])[0]))
