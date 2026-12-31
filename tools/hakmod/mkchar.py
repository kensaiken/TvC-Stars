import os,struct,re,sys
from fpk import entries
from prs import decompress
from fpkpack import pack
from translate import translate
from paths import EU,JP,SEQ,HERE
SRC=sys.argv[3] if len(sys.argv)>3 else 'hak'
J=JP+'chr/%s/'%SRC
code=sys.argv[1]; out=sys.argv[2]+'/fpack/chr/%s/'%code; os.makedirs(out,exist_ok=True)
def len2(W,i):
    h=W[i];t1=(h>>8)&0xff
    if t1&0xc0: p=i+2;t2=W[p]>>24
    elif t1&63<48: p=i;t2=h&0xff
    elif t1&63==63: p=i+2;t2=W[p]>>24
    else: p=i+1;t2=W[p]>>24
    return p+2 if (t2&0xc0 or t2&63==63) else p+1
def fix_ops(W,st=0x30):
    n=0
    W+=[0]*8   # keep the original end of file followed by 'end' words before appended trampolines
    for i in range(st,len(W)):
        if W[i]>>16==0x0e0f:
            e=len2(W,i);T=len(W);ins=W[i:e]+[0]
            W[i]=0x01320000;W[i+1]=T*4
            for k in range(i+2,e): W[k]=0
            W+=ins+[0x01320000,e*4];n+=1
    m=0;INS=[0x41202d13,0x20,0x41202a13,0x01000000,0]
    for i in range(st,len(W)-20):
        if W[i]==0x040c023f and W[i+1]==0x1f and W[i+4]==0x41203e20:
            e=i+4+14
            if W[e]==0x41204113: e+=3
            if W[e]==0x41202d13: continue
            T=len(W);ins=W[i:e]+INS
            W[i]=0x01320000;W[i+1]=T*4
            for k in range(i+2,e): W[k]=0
            W+=ins+[0x01320000,e*4];m+=1
    hs=0;PAT=[0x2d003f00,2,0x03000000,0x3f,0]
    for i in range(0x30 if st==0x30 else len(W),min(0x6000,len(W)-5)):
        if os.environ.get('HANDSHAKE','1')=='1' and W[i:i+5]==PAT and W[i+5]!=0x04156000:
            T=len(W);e=i+5
            W[i]=0x01320000;W[i+1]=T*4
            for k in range(i+2,e): W[k]=0
            wl=(T+5+4)*4
            W+=PAT+[0x04156000,0,0x3f000000,0x02000000,0x01000001,0x04036000,0,0x3f000000,0x02000000,0x01340000,wl,0x01320000,e*4];hs+=1
            break
    print('  0e0f fixed',n,' hitanim fixed',m,' handshake',hs)
    return W
def fix_eftfields(A,W):
    from model_data import EFT2C as E
    MAP={}
    for x,c in E.items():
        y=max(c,key=c.get)
        if y!=x and (x>=0x400 or c[y]>=2): MAP[x]=y
    n=0
    for i in range(1,len(A)):
        h=A[i-1];t1=h>>8&0xff;t2=h&0xff
        if (t1==0x2c or (t1&0xc0==0 and t1<0x30 and t2==0x2c)) and A[i] in MAP and W[i]==A[i]: W[i]=MAP[A[i]];n+=1
    print('  eft base-0x2c field fixes',n)
    return W
def fix_native(W):
    """JP native calls changed in EU: 4120 29 RR,XX -> 0401 RR XX (+ self-move pad); 4120 5d RR -> 4120 3c RR"""
    a=b=0
    for i in range(len(W)-1):
        w=W[i]
        if w>>8==0x412029 and W[i+1]<0x30:
            r=w&0xff;W[i]=0x04010000|(r<<8)|W[i+1];W[i+1]=0x04010000|(r<<8)|r;a+=1
        elif w>>8==0x41205d: W[i]=0x41203c00|(w&0xff);b+=1
    print('  native fixes 29:',a,'5d:',b)
    return W
AIRFALL=[0x04176000,0x6c,0x3f000000,0x85400480, 0x04176000,0x58,0x3f000000,0x00800000,
 0x04016000,0x1f8,0x3f000000,0x1e, 0x04016000,0x58,0x3f000000,0xe00, 0x04016000,0x1e8,0x3f000000,0x14,
 0x04016000,0x1ec,0x3f000000,0x14, 0x3335203f,0x64, 0x01320000,0x4010]
def fix_airstub(W):
    """EU Ken's air-special commands start moves 323-331; Hak has only a ground-return stub there (char snapped
    to the ground). Point them to an air-fall ending copied from the tail of EU Ken's air special m326."""
    if os.environ.get('AIRFIX','1')!='1': return W
    T=0xc0//4;old=W[T+323]
    if any(W[T+m]!=old for m in range(323,332)): print('  airfix: unexpected table');return W
    W=list(W)+[0]*8;at=len(W)*4;W+=AIRFALL
    for m in range(323,332): W[T+m]=at
    print('  airfix: moves 323-331 -> air fall at',hex(at))
    # Ken's specials/hypers are 'OK IN AIR'; Hak's are ground-only and snap him to the floor. Entry trampoline:
    # if [58]&0x400 (airborne) -> air fall, else original body.
    tr={}
    for m in ([] if os.environ.get('AIRGUARD','1')=='0' else list(range(304,323))+list(range(352,369))):
        o=W[T+m]
        if o not in tr:
            W+=[0]*8;tr[o]=len(W)*4;W+=[0x04036000,0x58,0x3f000000,0x400, 0x01340000,at, 0x01320000,o]
        W[T+m]=tr[o]
    print('  airfix: air guard on',len(tr),'special/hyper bodies')
    # camera waits ('01000001; 2c860000; 0134 back') with no camera program (111f) started just before: Hak's
    # lvl3 (m355) waits for a camera the EU engine never starts -> frozen screen. Turn the loop branch into fall-through.
    n=0
    for i in range(len(W)-3):
        if W[i]==0x01000001 and W[i+1]==0x2c860000 and W[i+2]==0x01340000 and W[i+3]==i*4:
            # 42030013 = the move runs its own custom camera (lvl3 m353/m355): that wait completes, keep it (2026-12-10)
            if not any(W[j] in (0x111f3f00,0x42030013) for j in range(max(0,i-40),i)):
                W[i+2]=0x01320000;W[i+3]=(i+4)*4;n+=1
    print('  camfix: unblocked',n,'camera waits')
    # air tech (EU Ken m160) sets [64]|=0x80000000 (EU-only flag, JP never sets it): Hak stays invisible after it.
    if os.environ.get('TECHFIX','0')=='1':
        k=0
        for i in range(len(W)-3):
            if list(W[i:i+4])==[0x04156000,0x64,0x3f000000,0x80000000]: W[i+3]=0;k+=1
        print('  techfix: cleared',k,'bit31 sets')
    # idle (m1): JP Hak picks random fidget variants (anims 0x140/0x141, 3732/3733 movement) -> slides backwards
    # in the EU engine. Make the variant branches fall through to the plain idle loop.
    if os.environ.get('IDLEFIX','1')=='1':
        o=W[T+1]//4;k=0
        for i in range(o,o+80):
            if W[i]==0x01330000 and W[i-1] in (0,1,0x0402023f) or (W[i]==0x01330000 and W[i-2]==0x0402023f):
                W[i+1]=(i+2)*4;k+=1
        print('  idlefix: disabled',k,'idle variants')
    # trail op 41020220 (reg, structA, structB): grafted JP moves keep JP struct offsets (not relocated, and JP struct
    # layout differs) -> engine reads a garbage segment count (0x20000000) and stalls ~1.5 s (lvl3 'freeze').
    # Point them to a valid EU trail pair (EU structs start 00000084 00000006) already in the seq (2026-12-14).
    if os.environ.get('PUSHFIX','1')=='1':
        # pushbox sphere (351e2002 flag 0x400) forward offset makes mirrored Haks overlap and drift together
        for i in range(len(W)-7):
            if W[i]==0x351e2002 and W[i+6]==0x400 and W[i+2]!=0: W[i+2]=0
    if os.environ.get('CALLFIX','1')=='1':
        # JP common sub 0x13d8 (zero X velocity regs 140/144) is EU 0x16c8 (+0x2f0), but calls were shifted +0x2cc -> 0x16a4
        # (zeroes the wrong regs): dash speed never cleared -> Hak keeps sliding while idle after a dash (2026-12-14).
        n=0
        for i in range(len(W)-1):
            if W[i]==0x013c0000 and W[i+1]==0x16a4: W[i+1]=0x16c8;n+=1
        print('  callfix:',n)
        # dash end copies velocity into the carry regs (JP 164/168/160 = EU 168/16c/164); the translator wrote 168 twice and 160
        # -> stale tiny carry velocity -> Hak walks by himself after any dash until he jumps (2026-12-14)
        m=0
        for i in range(len(W)-3):
            if W[i]==0x07016000 and W[i+1]==0x168 and W[i+2]==0x60000000 and W[i+3]==0x178: W[i+1]=0x16c;m+=1
            if W[i]==0x04016000 and W[i+1]==0x160 and W[i+2]==0x60000000 and W[i+3]==0x170: W[i+1]=0x164;m+=1
        print('  velfix:',m)
    if os.environ.get('RESTARTFIX','1')=='1':
        # training RESTART kills the stick children but not their creator; JP re-creates them via eft idx0.
        # chr init sets chr flag F (6700 bit 0x04000000); intro m40: F set (match start) -> clear F, else (restart) -> post eft idx0.
        assert W[4]==0x01320000
        hb=len(W)*4;W+=[0x04176700,0,0x3f000000,0x04000000,0x01320000,W[5]];W[5]=hb
        m40=W[0xc0//4+40];assert W[m40//4]==0x34040020
        b=len(W)*4;A=b+64
        W+=[W[m40//4],W[m40//4+1],W[m40//4+2],0x04036700,0,0x3f000000,0x04000000,0x01330000,A,
            0x3c003f00,0xffffffff,0x20000000,0x22,0,0x01320000,m40+12,
            0x04156700,0,0x3f000000,0x04000000,0x01320000,m40+12]
        W[m40//4:m40//4+3]=[0x01320000,b,0];print('  restartfix: m40 hook')
    if os.environ.get('TRAILFIX','1')=='1':
        ok=lambda a: a%4==0 and a//4+1<len(W) and W[a//4]==0x84 and W[a//4+1]==6
        good=None
        for i in range(len(W)-4):
            if W[i]==0x41020220 and ok(W[i+2]): good=(W[i+2],W[i+3]);break
        k=0
        if good:
            for i in range(len(W)-4):
                if W[i]==0x41020220 and not ok(W[i+2]): W[i+2],W[i+3]=good;k+=1
        print('  trailfix: retargeted',k,'trail ops to',good and tuple(hex(x) for x in good))
    # black floor: common effect #11 (3c00 ... 000b0000) in crouch heavy m261 paints a huge dark area with Hak data
    # in the EU engine (JP shows only small dust). Skip the op with a jump over its 5 words (2026-12-14).
    if os.environ.get('FLOORFIX','1')=='1':
        P=[0x3c003f00,0xffffffff,0x20000000,0x22,0x000b0000];k=0
        for i in range(len(W)-5):
            if list(W[i:i+5])==P: W[i]=0x01320000;W[i+1]=(i+5)*4;k+=1
        print('  floorfix: skipped',k,'effect-11 ops')
    return W
def conv_chr(raw):
    if os.environ.get('INV'):
        from inv import build
        W,st=build(raw)
        W=fix_ops(W,st)
        W=fix_airstub(W)
        for pr in [x for x in os.environ.get('MAPTEST','').split(',') if x]:
            a_,b_=map(int,pr.split(':'));W[0xc0//4+a_]=W[0xc0//4+b_];print('  MAPTEST',a_,'->',b_)
        return struct.pack('>%dI'%len(W),*W)
    W=list(struct.unpack('>%dI'%(len(raw)//4),raw))
    W,done,gaps,amb=translate(W,1)
    W[0]=0x11
    W=fix_ops(W)
    g=os.environ.get('GRAFT')
    if g:
        from graft import graft,posmap
        from align2 import load
        A=list(struct.unpack('>%dI'%(len(raw)//4),raw));ta=[A[0xc0//4+i] for i in range(306)]
        B,tb=load(SEQ+'eu_gac_chr_0000.seq')
        Ak,tak=load(SEQ+'jp_gac_chr_0000.seq')
        M=posmap(Ak,tak,B,tb)
        ext=None
        if SRC!='gac':
            M2=posmap(A,ta,Ak,tak)   # JP Ken pos -> JP src pos
            ext=lambda x: (M2[x//4]*4 if x//4 in M2 else None)
        lo,hi=map(int,g.split('-'))
        ok,bad=graft(W,Ak,tak,B,tb,range(lo,hi+1),M,ext)
        print('  grafted',ok,'failed',bad)
    if os.environ.get('HDR80'): W[7]=0x80
    if os.environ.get('HDR80') and W[0x19]==0x100: W[0x19]=0x80
    print('  chr seq: translated',done,'gaps',sum(gaps.values()),'amb',sum(amb.values()))
    return struct.pack('>%dI'%len(W),*W)
def load(src):
    d,es=entries(J+src+'.fpk');return struct.unpack('>I',d[:4])[0],[(n,decompress(d[o:o+c])[0] if c else b'') for n,_,o,c,u in es]
cache={}
EUSW=[x for x in os.environ.get('EUSWAP','cpu/').split(',') if x]  # cpu/: EU Ken AI drives Hak (JP AI idles)
EUD=EU+'chr/gac/'
for k in range(5):
    ident,items=load('0100' if k==1 else '0000')
    if EUSW:
        d,es=entries(EUD+('0100' if k==1 else '0000')+'.fpk');EI={n:(decompress(d[o:o+c])[0] if c else b'') for n,_,o,c,u in es}
    res=[]
    for n,raw in items:
        if any(x in n for x in EUSW) and n.replace('/%s/'%SRC,'/gac/') in EI:
            res.append((n.replace('/%s/'%SRC,'/%s/'%code),EI[n.replace('/%s/'%SRC,'/gac/')]));print('  EU file',n);continue
        if n=='eft/chr/%s/1000.seq'%SRC:
            if 'eft' not in cache:
                W=list(struct.unpack('>%dI'%(len(raw)//4),raw));A0=list(W);W,done,gaps,amb=translate(W,1);W=fix_eftfields(A0,W);W=fix_native(W)
                print('  eft seq: translated',done,'gaps',sum(gaps.values()),'amb',sum(amb.values()))
                for i in range(len(W)-2):
                    if W[i]==0x3d180204 and W[i+1]==0 and W[i+2]!=0x04176700:
                        # wait for the chr ready bit, then clear it. The code is appended after 8 zero words:
                        # effect objects may start a thread at the original end of file and must hit 'end' there.
                        W+=[0]*8
                        T=len(W);W[i]=0x01320000;W[i+1]=T*4
                        L=(T+2)*4;L2=(T+2+4+2+4+2)*4
                        W+=[0x3d180204,0, 0x04036700,0,0x3f000000,0x02000000, 0x01330000,L2, 0x04176700,0,0x3f000000,0x02000000, 0x01320000,(i+2)*4, 0x01000001, 0x01320000,L];print('  eft ready-clear added');break
                cache['eft']=struct.pack('>%dI'%len(W),*W)
            raw=cache['eft']
            # Hak: hand-validated effect script (fix0d07 + init trampoline + 1b04 jump + 4th spawn = glove with own
            # copy of the hand program minus the 0e1c material op). Built by hand in session 2026-12-10, see memory.
            if SRC=='hak':
                import eftpatch;raw=eftpatch.apply(dict(items)[n],HERE+'hak_eft.patch');print('  eft seq: hand-made script (JP disc + hak_eft.patch)')
            raw=re.sub(rb'chr/(?:gac|%s)/'%SRC.encode(),b'chr/%s/'%code.encode(),raw)   # resource paths -> target slot dir
        if n=='cpu/%s/0010.seq'%SRC and os.environ.get('CPUTR','1')=='1':
            if 'cpu' not in cache:
                W=list(struct.unpack('>%dI'%(len(raw)//4),raw));W,done,gaps,amb=translate(W,1)
                FLD={4588:4632,17432:17488}
                for j in range(1,len(W)):
                    if (W[j-1]&0xff00ffff)==0x04006100 and W[j] in FLD: W[j]=FLD[W[j]];done+=1
                W=fix_ops(W)
                print('  cpu seq: translated',done,'gaps',sum(gaps.values()))
                cache['cpu']=struct.pack('>%dI'%len(W),*W)
            raw=cache['cpu']
        if n=='chr/%s/0000.seq'%SRC:
            if 'chr' not in cache: cache['chr']=conv_chr(raw)
            raw=cache['chr']
        if SRC=='hak' and re.match(r'^eft/chr/hak/1[01]02\.brres$',n):
            from glovefix import fix as _gf
            raw=_gf(raw);print('  glove model fixed',n)
        if n.endswith('.breff') and raw[4:8]==b'\xfe\xff\x00\x09':
            from breffconv import convert as _bc
            raw=_bc(raw);print('  breff v9->v11',n)
        if n.endswith('.breff') and SRC=='hak':
            # engine looks emitters up as PAR_<upper name>_%03d; chr_alias '1 9 hak' makes it use id 9 = 'TS2'
            raw=raw.replace(b'PAR_HAK_',b'PAR_TS2_');print('  breff emitters PAR_HAK_ -> PAR_TS2_')
        if n.endswith('.breft') and raw[4:8]==b'\xfe\xff\x00\x09':
            from breftconv import convert as _tc
            raw=_tc(raw);print('  breft v9->v11',n)
        if SRC=='hak' and re.match(r'^chr/hak/0\d00\.brres$',n):
            from hidefaces import hide
            raw,nh=hide(raw);print('  hidden alt faces',n,nh)
        n=n.replace('/%s/'%SRC,'/%s/'%code)
        if n.endswith('.seq'): raw=raw.replace(('/%s/'%SRC).encode(),('/%s/'%code).encode())
        n=re.sub(r'^(chr/%s/)0\d(0\d\.(?:brres|brplt))$'%code,lambda m:m.group(1)+'0%d'%k+m.group(2),n)
        res.append((n,raw))
    open(out+'0%d00.fpk'%k,'wb').write(pack(res,ident))
# runtime char alias: slot id -> JP id + internal name (face/eye/mouth anim names, id==9 checks)
SLOT={'gac':1,'cas':2,'tek':3,'pol':4,'yat':5,'dro':6,'ipa':7,'jun':8,'ts2':9}
if SRC=='hak' and code in SLOT:   # '9 9 hak' (own id 9 slot): face names 'hak', id 9 shown on the select ring
    open(sys.argv[2]+'/chr_alias.txt','w').write('%d 9 hak'%SLOT[code])
# English command list (training pause menu) for Hakushon
if SRC=='hak':
    import mkcmdtex,tempfile
    from fpk import entries as _ent
    from prs import decompress as _dec
    jd,je=_ent(JP+'chrtex/hak/command.fpk');T=tempfile.mkdtemp()
    for nn,_,o,c,u in je: open(T+'/'+nn.split('/')[-1],'wb').write(_dec(jd[o:o+c])[0])
    mkcmdtex.build(T+'/command.brtex',T+'/command.brplt',T+'/o.brtex',T+'/o.brplt')
    EC=EU+'chrtex/us/%s/command.fpk'%code
    ed,ee=_ent(EC);items=[]
    for nn,_,o,c,u in ee:
        b=nn.split('/')[-1]
        raw={'command.brtex':open(T+'/o.brtex','rb').read(),'command.brplt':open(T+'/o.brplt','rb').read()}.get(b) or (_dec(ed[o:o+c])[0] if c else b'')
        items.append((nn,raw))
    od=sys.argv[2]+'/fpack/chrtex/us/%s/'%code;os.makedirs(od,exist_ok=True)
    import mkui,mkgauge;mkui.build(code,sys.argv[2]);mkgauge.build(code,sys.argv[2]);
    if code=="ts2": mkgauge.build_gauge_seq(code,sys.argv[2])
    import mkmenu;mkmenu.build(code,sys.argv[2]);mkmenu.build_stg(code,sys.argv[2]);mkmenu.build_misc(code,sys.argv[2]);import mkgallery;mkgallery.build(code,sys.argv[2])
    open(od+'command.fpk','wb').write(pack(items,struct.unpack('>I',ed[:4])[0]));print('  command list (English) written')
print('ok')
