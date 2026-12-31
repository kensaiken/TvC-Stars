"""Usage: rot_extrae.py <DATA folder> <work folder>. Lists the sign-shaped textures of the disc into lbl.pk (game art: never publish it)"""
import struct,sys,os,glob,pickle
H=os.path.dirname(os.path.abspath(__file__));sys.path[:0]=[H+'/../hakmod',H+'/..']
from fpk import entries
from prs import decompress
from texnames import texlist
from tpl import u8files,tplinfo
import xxhash
F=sys.argv[1]+'/files/fpack/'
BP={0:(8,8,4),1:(8,4,8),2:(8,4,8),3:(4,4,16),4:(4,4,16),5:(4,4,16),6:(4,4,32),8:(8,8,4),9:(8,4,8),10:(4,4,16),14:(8,8,4)}
def sz(W,H,f):
    a,b,c=BP[f];return ((W+a-1)//a)*((H+b-1)//b)*a*b*c//8
T={};nf=0
def add(src,nm,raw,W,H,f,pal=None):
    if f not in BP or W<64 or H>200 or W<H*1.6: return
    h=xxhash.xxh64(raw[:sz(W,H,f)]).intdigest()
    T.setdefault(h,dict(W=W,H=H,f=f,n=set(),s=set(),raw=raw[:sz(W,H,f)],pal=pal));T[h]['n'].add(nm);T[h]['s'].add(src)
def walk(src,n,r,d=0):
    if r[:4]==b'\x55\xaa\x38\x2d' and d<4:
        U=u8files(r)
        for k,(a,b) in U.items(): walk(src,k,r[a:a+b],d+1)
    elif r[:4]==b'\x00\x20\xaf\x30':
        try:
            for k,(W,H,f,do,po) in enumerate(tplinfo(r)): 
                pal=None
                if f in(8,9):
                    c,_,_,pf,pd=struct.unpack_from('>HBBII',r,po);pal=(pf,r[pd:pd+2*c])
                add(src,n.split('/')[-1],r[do:],W,H,f,pal)
        except Exception as e: pass
    elif r[:4]==b'bres':
        for nm,i,o,W,H,f in texlist(r): add(src,nm,r[o:],W,H,f)
for d in ('menu','cmn','game'):
    for p in glob.glob(F+d+'/**/*.fpk',recursive=True):
        try: D,es=entries(p)
        except Exception as e: print('ERR',p,e);continue
        for n,_,o,k,u in es:
            r=D[o:o+k]
            try:
                if k!=u:r=decompress(r)[0]
            except Exception as e: continue
            walk(os.path.relpath(p,F).replace('\\','/'),n,r);nf+=1
# small words of the survival / time attack results (palettes in a file of their own)
D,es=entries(F+'menu/007/0000.fpk');R={n.split('.')[-1]:(D[o:o+k] if k==u else decompress(D[o:o+k])[0]) for n,_,o,k,u in es if '/passward/' in n}
P={};r=R['brplt'];i=r.find(b'PLT0')
while i>=0:
    do,no,pf,c=struct.unpack_from('>IiIH',r,i+0x10);P[r[i+no:i+no+40].split(b'\0')[0].decode()]=(pf,r[i+do:i+do+2*c]);i=r.find(b'PLT0',i+4)
r=R['brtex']
for nm,i,o,W,H,f in texlist(r):
    if nm in('pass_pass','pass_score','pass_wins','pass_stage','pass_time'):
        raw=r[o:o+sz(W,H,f)];T[xxhash.xxh64(raw).intdigest()]=dict(W=W,H=H,f=f,n={nm},s={'menu/007/0000.fpk'},raw=raw,pal=P[nm])
pickle.dump(T,open(sys.argv[2]+'/lbl.pk','wb'))
print(nf,len(T))
for h,t in sorted(T.items(),key=lambda x:sorted(x[1]['s'])[0]+sorted(x[1]['n'])[0]): print('%016x %dx%d f%d %s %s'%(h,t['W'],t['H'],t['f'],','.join(sorted(t['n']))[:50],','.join(sorted(t['s']))[:30]))
