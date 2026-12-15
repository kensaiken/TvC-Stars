"""Hakushon effect script as a patch: hak_eft.patch holds only our own words; the rest is copied from the player's JP disc.
Lines: '# <sha256 of source> <sha256 of result>', 'c <first word> <count>' (copy from source), 'w <hex words>' (ours).
python eftpatch.py make <jp_eft.seq> <our.seq> <out.patch>"""
import hashlib,struct,sys
sha=lambda b:hashlib.sha256(b).hexdigest()
def words(b): return list(struct.unpack('>%dI'%(len(b)//4),b[:len(b)//4*4]))
def apply(src,patch):
    L=open(patch).read().split('\n');_,hs,hd=L[0].split()
    if sha(src)!=hs: raise SystemExit('eft script of the JP disc is not the expected one')
    A=words(src);out=[]
    for l in L[1:]:
        p=l.split()
        if not p: continue
        if p[0]=='c': out+=A[int(p[1]):int(p[1])+int(p[2])]
        else: out+=[int(x,16) for x in p[1:]]
    r=struct.pack('>%dI'%len(out),*out)
    if sha(r)!=hd: raise SystemExit('eft patch: wrong result')
    return r
def make(a,b):
    import difflib
    A,B=words(a),words(b);assert len(b)%4==0
    out=['# %s %s'%(sha(a),sha(b))]
    for op,i1,i2,j1,j2 in difflib.SequenceMatcher(None,A,B,autojunk=False).get_opcodes():
        if op=='equal': out.append('c %d %d'%(i1,i2-i1))
        elif j2>j1: out.append('w '+' '.join('%x'%v for v in B[j1:j2]))
    return '\n'.join(out)+'\n'
if __name__=='__main__':
    a=open(sys.argv[2],'rb').read();b=open(sys.argv[3],'rb').read();open(sys.argv[4],'w',newline='\n').write(make(a,b))
    assert apply(a,sys.argv[4])==b;print('ok')
