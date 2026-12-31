"""Texts of the game. usage: textos.py FILES_DIR OUT.json  -> [{id,h,s,w,f}]: hash of the letters, text, widest line, where it is.
The output has the game's own text: it stays on the translator's PC, never in the repository (the shipped files only carry hashes)."""
import sys,glob,struct,json,os,hashlib
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','hakmod'))
from fpk import entries
from prs import decompress
import endtxt
TAG=b'\x06\x11\x06\x20'
def fnv(b):
    h=1469598103934665603
    for c in b:h=(h^c)*1099511628211&0xffffffffffffffff
    return h
def show(g):
    s=''
    for c in g:
        t=endtxt.G.get(c)
        s+='\\n' if c==0x4100 else t if t and len(t)==1 and t not in '{}\\\n' else '{%x}'%c
    return s
def texts(F):
    T={};seen=set()
    def scan(r,w):
        i=r.find(TAG)
        while i>=0:
            if i+0x18<=len(r):
                f2=struct.unpack_from('<H',r,i+8)[0];b=r[i+0x18:i+0x18+f2]
                if f2>1 and len(b)==f2 and not f2&1:T.setdefault(b,[]).append(w)
            i=r.find(TAG,i+4)
    for p in sorted(glob.glob(F+'/fpack/**/*.fpk',recursive=True)):
        if os.path.getsize(p)>60<<20:continue
        try:d,es=entries(p)
        except Exception:continue
        for nm,_,o,k,u in es:
            if not nm.endswith(('.seq','.bin','.dat','.txt')):continue
            h=hashlib.md5(d[o:o+k]).digest()
            if h in seen:continue
            seen.add(h);scan(decompress(d[o:o+k])[0] if k!=u else d[o:o+u],os.path.relpath(p,F).replace('\\','/')[6:-4]+':'+nm)
    return T
if __name__=='__main__':
    T=texts(sys.argv[1]);o=[{'id':i,'h':'%016x'%fnv(b),'s':show(struct.unpack('<%dH'%(len(b)//2),b)),'f':w[0]} for i,(b,w) in enumerate(T.items())]
    json.dump(o,open(sys.argv[2],'w',encoding='utf-8'),ensure_ascii=False,indent=0);print(len(o),'texts')
