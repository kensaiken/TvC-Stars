import struct
from align2 import load
from paths import SEQ
from translate import translate
from graft import posmap,is_off_slot
KFIX={0x1344:0x1610,0x2a4c:0x2ddc}
OWN=[1,29,40,41,42,45,46]+list(range(256,306))
import os as _os
X=_os.environ.get('OWNX','306-331,352-369,418-555')
for _r in X.split(','):
    if _r:
        _a,_b=map(int,_r.split('-'));OWN+=list(range(_a,_b+1))
SIMSKIP=set()
def extra_slots(Y):
    """indexes of code-offset operands not covered by is_off_slot"""
    out=set();n=len(Y)
    for k in range(n-1):
        w=Y[k];op=w>>16
        if w==0x4200203f and k+2<n: out.add(k+2)
        elif w==0x41040020 and k+3<n: out|={k+2,k+3}
        elif op==0x0150 and k+2<n and 0<Y[k+2]<64:
            for q in range(Y[k+2]):
                if k+3+q<n: out.add(k+3+q)
        elif op==0x0803:
            t1=(w>>8)&0xff;t2=w&0xff
            if t2==0x3f and t1&0xc0==0 and t1!=0x3f: out.add(k+1)
            elif t2==0 and t1&0xc0==0 and 0x40<=t1<0x80 and k+3<n and Y[k+2]==0x3f000000: out.add(k+3)
        elif w==0x040a0013: out.add(k+1)
        elif op==0x0f1a and k+3<n: out|={k+2,k+3}
        elif w==0x47010000: out.add(k+1)
    return out
def build(hak_raw):
    E,te=load(SEQ+'eu_gac_chr_0000.seq');K,tk=load(SEQ+'jp_gac_chr_0000.seq')
    A=list(struct.unpack('>%dI'%(len(hak_raw)//4),hak_raw));ta=[A[0xc0//4+i] for i in range(len(te))]
    Hn,_,_,_=translate(list(A),1)      # translated Hak, same layout as A
    XF={0x4494:0x44d0,0x44c4:0x4500,0x463c:0x46bc}
    nx=0
    for i in range(1,len(A)):
        P=A[i-1]
        if A[i] in XF and Hn[i]==A[i] and (((P>>24) in (4,7,8,9) and (((P>>8)&0xff)==0x60 or (P&0xff)==0x60)) or P==0x60000000): Hn[i]=XF[A[i]];nx+=1
    print('  INV extra field fixes',nx)
    # JP timers [4488]/[4494] (+0x3c in EU). The model mistranslated JP m160 '[4488]=999;[4494]=999' as
    # '[64]=0x1e7;[44d0]=0x80040000' (EU Ken writes [64] flags there) -> flag 0x64 garbage = Hak invisible/stuck.
    FF={0x4488:0x44c4,0x4494:0x44d0};nf=0
    for i in range(1,len(A)-2):
        P=A[i-1]
        if A[i] in FF and (P>>24) in (4,7,8,9) and (((P>>8)&0xff)==0x60 or (P&0xff)==0x60):
            if Hn[i]!=FF[A[i]]: Hn[i]=FF[A[i]];nf+=1
            if P==0x04016000 and A[i+1]==0x3f000000 and Hn[i+2]!=A[i+2]: Hn[i+2]=A[i+2];nf+=1
    print('  INV timer field fixes',nf)
    M1=posmap(K,tk,A,ta)    # JP Hak idx -> JP Ken idx
    M2=posmap(E,te,K,tk)    # JP Ken idx -> EU Ken idx
    T=list(E);T[0]=0x11
    T[9]=Hn[9];T[0x19]=Hn[0x19]   # HP etc from Hak header
    sa=sorted(set(ta)|{len(A)*4})
    rng={}
    for m in OWN:
        a0=ta[m];a1=sa[sa.index(a0)+1];rng[a0]=a1
    def rw(Y,base=0):
        """JP->EU operand-format fixes; returns new words and old->new local index map"""
        Z=[];mp=[];k=0;n=len(Y);air=False;lastair=-99
        while k<n:
            w=Y[k]
            if w==0x350c0020: mp.append(len(Z));Z+=[w,0];k+=1;CNT['350c']+=1;continue
            if w==0x344a0020 and k+4<n:
                for q in range(5): mp.append(len(Z)+q)
                Z+=[0x344b0020,Y[k+1],Y[k+2]^0x80000000,Y[k+3],Y[k+4]];k+=5;CNT['344a']+=1;continue
            if w==0x333f0020: mp.append(len(Z));Z+=[0x0401133f,1];k+=1;CNT['333f']+=1;continue
            if w==0x36342000 and Y[k+1:k+5]==[0x04016000,0x44a4,0x3f000000,0]:
                # JP '3634 ; [446c]=0' -> EU '360c203f 0'
                for _ in range(5): mp.append(len(Z))
                Z+=[0x360c203f,0];k+=5;CNT['3634']+=1;continue
            if w==0x343c0020 and k+5<n and Y[k+1]==0x34323f00:
                mp.append(len(Z));Z.append(w)
                for q in range(5): mp.append(len(Z))
                k+=6;CNT['343c']+=1;continue
            if w==0x08011360 and k+6<n and Y[k+2]==0x040a0013 and Y[k+4]==0x04035300 and Y[k+6]==0x3f000000 and Y[k+5] in (0x58,0x60,0x6c):
                # JP 'other object field test' idiom -> EU op 32170060 <objfield> 4 <K>
                for _ in range(7): mp.append(len(Z))
                Z+=[0x32170060,Y[k+1],4,{0x58:1,0x60:3,0x6c:6}[Y[k+5]]];k+=7;CNT['3217']+=1;continue
            if w==0x0401023f: air=(len(Z)-lastair)<40
            if w==0x34040020 and air and k+5<n and k>0 and Y[k-1]==0x0f060027 and Y[k+1:k+6]==[3,0,0x3437203f,0,0]:
                for _ in range(6): mp.append(len(Z))
                k+=6;CNT['airend']+=1;continue
            if w==0x3437203f and k+2<n:
                # EU removed 'velocity keep' 3437 0 0; air-move prologues became 3410/0133/3404 3 0/[3437 1 0]/3643/clr 400400/set b00001
                q=k+3;extra=[]
                if Y[k+1:k+3]==[0,0] and q+2<n and Y[q]==0x3437203f and Y[q+1:q+3]==[1,0]: extra=[0x3437203f,1,0];q+=3
                if q+9<n and Y[q]==0x36430020 and Y[q+2]==4 and Y[q+3:q+7]==[0x04156000,0x58,0x3f000000,0x400000] and (Y[k+1:k+3]==[0,0] or Y[k+1:k+3]==[1,0]):
                    if Y[k+1:k+3]==[1,0] and not extra: extra=[0x3437203f,1,0]
                    if os.environ.get('KEEP3437') and Y[k+1:k+3]==[0,0]: extra=[0x3437203f,0,0]+extra
                    for _ in range(k,q+7): mp.append(len(Z))
                    a=(base+len(Z))*4
                    Z+=[0x34100020,0x01330000,a+24,0x34040020,3,0]+extra+[0x36430020,Y[q+1],4,0x04156000,0x58,0x3f000000,0x400400,0x04176000,0x58,0x3f000000,0xb00001]
                    k=q+7;CNT['air3437']+=1;lastair=len(Z);continue
                if Y[k+1:k+3]==[0,0]:
                    for _ in range(3): mp.append(len(Z))
                    k+=3;CNT['drop3437']+=1;continue
            mp.append(len(Z));Z.append(w);k+=1
        return Z,mp
    import collections;CNT=collections.Counter()
    import os
    st=os.environ.get('STOPAT')
    if st:
        q=int(st,16)//4;Hn[q]=0x01000001;Hn[q+1]=0x01320000;Hn[q+2]=0xFFFF0000|q   # marker, fixed below
    D={};chunks=[];base=len(T)
    for a0,a1 in sorted(rng.items()):
        Y=Hn[a0//4:a1//4];Z,mp=rw(Y,base)
        for k in range(len(Y)): D[a0//4+k]=base+mp[k]
        chunks.append(list(Y));base+=len(Z)
    start=len(T);bad=0;ok=0
    for Y in chunks:
        XS=extra_slots(Y)
        for k in range(1,len(Y)):
            if k in XS and Y[k]%4==0 and 0x3000<=Y[k]<len(A)*4 and not is_off_slot(Y,k):
                v=Y[k]//4
                if v in D: Y[k]=D[v]*4;CNT['xslot']+=1
                elif v in M1 and M1[v] in M2: Y[k]=M2[M1[v]]*4;CNT['xslot_ken']+=1
                else: CNT['xslot_bad']+=1
                continue
            if is_off_slot(Y,k):
                v=Y[k]//4
                if v in D: Y[k]=D[v]*4;ok+=1
                elif v in M1 and M1[v] in M2: Y[k]=M2[M1[v]]*4;ok+=1
                elif v in M1 and M1[v]*4 in KFIX: Y[k]=KFIX[M1[v]*4];ok+=1
                else: bad+=1
        T+=rw(Y,len(T))[0]
    if st:
        for j in range(start,len(T)-2):
            if T[j]==0x01000001 and T[j+1]==0x01320000 and T[j+2]>>16==0xFFFF: T[j+2]=j*4;print('  STOP at',hex(j*4))
    print('  INV fmt fixes',dict(CNT))
    for m in OWN: T[0xc0//4+m]=D[ta[m]//4]*4
    # Ken code (init routine, shared subs) that still calls into the bodies of moves replaced by Hak:
    # send those calls to Hak's version (e.g. init -> hurtbox/attack-box definitions in m703, thread in m639)
    iM2={v:k for k,v in M2.items()};iM1={v:k for k,v in M1.items()}
    se=sorted(set(te)|{len(E)*4});ownE=[]
    for m in OWN:
        a0=te[m];a1=se[se.index(a0)+1];ownE.append((a0//4,a1//4))
    def inown(v): return any(a<=v<b for a,b in ownE)
    rr=0;rbad=[]
    for k in range(1,start):
        if not is_off_slot(T,k) or T[k]%4: continue
        v=T[k]//4
        if not inown(v) or any(T[0xc0//4+m]==T[k] for m in ()): continue
        jk=iM2.get(v);jh=iM1.get(jk) if jk is not None else None
        if jh is not None and jh in D: T[k]=D[jh]*4;rr+=1
        else: rbad.append(hex(v*4))
    print('  INV Ken->Hak redirected refs',rr,'unmapped',len(rbad),rbad[:8])
    # Hak (JP) never writes 3338 slot 0 (Ken base moves reset it -> kills Hak's persistent eft state)
    n33=[0,0]
    for k in range(4,start-2):
        if T[k]==0x33380020 and T[k+1]==0 and not inown(k):
            if T[k-3]==0x33380020 and T[k-2]==1: T[k+1]=1;T[k+2]=T[k-1];n33[0]+=1
            else: n33[1]+=1
    print('  INV 3338 slot0 neutralized',n33)
    for m in [int(x) for x in os.environ.get('DISABLE','').split(',') if x]: T[0xc0//4+m]=T[0xc0//4+1];print('  disabled m%d'%m)
    print('  INV: base EU Ken',start,'words; grafted',len(T)-start,'refs ok',ok,'unmapped',bad)
    return T,start
