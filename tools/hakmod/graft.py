import difflib,bisect
from align2 import load
JUMPOPS={0x32,0x33,0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x3b,0x3c}
def segs(W,t):
    s=sorted(set(t));b=[0]+s+[len(W)*4];return [(b[i],b[i+1]) for i in range(len(b)-1) if b[i+1]>b[i]]
def seg_of(t,W):
    s=sorted(set(t))
    return s
def posmap(A,ta,B,tb):
    """map word index in B -> word index in A, aligning head, each move (by index), and tail"""
    M={}
    def al(a0,a1,b0,b1):
        X=A[a0:a1];Y=B[b0:b1]
        aj=len(X)+len(Y)>40000
        for op,i1,i2,j1,j2 in difflib.SequenceMatcher(None,X,Y,autojunk=aj).get_opcodes():
            if op=='equal' or (op=='replace' and i2-i1==j2-j1):
                for k in range(i2-i1): M[b0+j1+k]=a0+i1+k
    sa=sorted(set(ta)|{len(A)*4});sb=sorted(set(tb)|{len(B)*4})
    al(0,min(ta)//4,0,min(tb)//4)
    for i in range(len(ta)):
        a0=ta[i];b0=tb[i];a1=sa[sa.index(a0)+1];b1=sb[sb.index(b0)+1]
        if len(range(a0,a1))<60000: al(a0//4,a1//4,b0//4,b1//4)
    return M
def is_off_slot(Y,k):
    h=Y[k-1]
    if (h>>24)==1 and ((h>>16)&0xff) in JUMPOPS and (h&0xffff)==0: return True
    if (h>>16)==0x0102: return True
    return False
def graft(T,A,ta,B,tb,moves,M=None,extra_map=None):
    """T: target words (JP layout, list, modified in place); A/ta: JP raw same layout as T; B/tb: EU donor"""
    if M is None: M=posmap(A,ta,B,tb)
    sb=sorted(set(tb)|{len(B)*4})
    ok=0;bad=[]
    for m in moves:
        b0=tb[m];b1=sb[sb.index(b0)+1];Y=list(B[b0//4:b1//4]);base=len(T)*4
        fail=False
        for k in range(1,len(Y)):
            if is_off_slot(Y,k):
                v=Y[k]
                if b0<=v<b1: Y[k]=base+(v-b0)
                elif v//4 in M:
                    x=M[v//4]*4
                    if extra_map: x=extra_map(x)
                    if x is None: fail=True;break
                    Y[k]=x
                else: fail=True;break
        if fail: bad.append(m);continue
        T+=Y;T[0xc0//4+m]=base;ok+=1
    return ok,bad
