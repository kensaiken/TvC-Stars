"""Attack parameters of effect objects (op 1515), JP -> EU layout.
EU has one more hit-effect pair (JP '9 0' -> EU 'ffffffff 0 a 0'), so the block is 0x68 bytes instead of 0x60, and the
position list it points to starts with 1 (JP 0) and ends with 0x800 (JP ffffffff). Read as EU, an unconverted block
gives a garbage list offset: arcade crash in f_8007C3B0 when the stick's attack starts.
Converted blocks go at the end of the file so that no other offset changes.   python atkfix.py <in.seq> <out.seq>"""
import struct,sys
def fix(W):
    W=list(W);new={};lists=set();N=len(W)
    for i in range(N-8):
        if W[i]>>16!=0x1515: continue
        n=1 if W[i]&0xff!=0x2c else 3                       # destination operand: 1 word, or 3 (0x2c form)
        k=next((k for k in range(i+n,i+9) if W[k+1]==W[k]+0x60 and 0x40<W[k]<N*4),None)
        if k is None: continue
        p=W[k]
        if p not in new:
            B=W[p//4:p//4+24]
            assert B[7]==0x400 and B[15]==0x3f800000 and B[18:22]==[9,0,0xffffffff,0]
            if B[1]&0xffff==0x11c: B[1]-=8                  # as in the characters both versions have
            lists.add(B[22]);new[p]=len(W)*4
            W+=B[:18]+[0xffffffff,0,10,0]+B[20:24]
        W[k]=new[p]
    for l in lists:
        l//=4;assert W[l]==0
        while W[l]!=0xffffffff: W[l]=1;l+=5
        W[l]=0x800
    return W,len(new)
if __name__=='__main__':
    d=open(sys.argv[1],'rb').read();W,n=fix(struct.unpack('>%dI'%(len(d)//4),d))
    open(sys.argv[2],'wb').write(struct.pack('>%dI'%len(W),*W));print('attack blocks converted',n)
