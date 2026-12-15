"""Hak arcade ending for the EU disc: story/ts2 (images) + story/cmn script with English text."""
import sys,struct,os;sys.path.insert(0,os.path.dirname(__file__))
from fpk import entries;from prs import decompress
import endtxt
from paths import EU as EU_
NAR=None
HAK='Hakushon Daimao';SHI='Shinden Pilot';CAP='Ayatora Kai Captain';PIL='Ayatora Kai Pilot'
# (speaker or None for narration, lines)
TXT=[
 (None,["Right after defeating Yami, Hakushon","Daimao was swallowed by twisted space."]),
 (None,["After drifting between dimensions for days,","his stomach completely empty...","a dazzling vortex of light engulfs him."]),
 (HAK,["Th-this feeling...!?","Could I finally be going back","to my own world, de gojaru!?"]),
 (None,["~ 19XX, over the sea near Midway ~"]),
 (SHI,["Damn! What firepower...","I can't even get close...!"]),
 (CAP,["Fuhahaha! Our mega-bomber Ayatora","Kai has no blind spots! All hands,","shoot down that dragonfly!"]),
 (SHI,["Tch! If only, for just one moment,","there was a gap in this barrage...!"]),
 (PIL,["!? Wh-what...! Urgent report!!","Another flying object is closing in!!","It's unidentified!!"]),
 (CAP,["Stop making a fuss!","Turn the turrets and mow it down!!"]),
 (PIL,["Yes, sir!! All turrets, fire!!"]),
 (HAK,["Ororo~n!","Where am I, de gojaru!?","I can't eat fireworks, de gojaru~!!"]),
 (CAP,["Why!? Why can't we even graze it...?","What in the world is that thing!?"]),
 (SHI,["...!!","The barrage is thinning...!?","It's now or never! Close in!!"]),
 (HAK,["Ororo~n!","I'm so hungry I could die, de gojaru~!","Kan-chan~! Akubi~!!"]),
]
NL=0x4100
def enc(s): return [endtxt.R[c] for c in s]
def lines_of(w):
    L=[[]]
    for v in w:
        if v==NL: L.append([])
        else: L[-1].append(v)
    return L
def build_block(old,spk,lines):
    """old: JP glyph words (padding stripped). Keep JP control prefix/suffix and line layout."""
    L=lines_of(old)
    if spk is None:
        # narration: keep leading control lines (no glyph < 0x100 other than 0/1 codes) and trailing codes
        isT=[any(0x20<v<0x4000 and v!=0x4600 for v in l) for l in L]
        first=isT.index(True);last=len(L)-1-isT[::-1].index(True)
        tail=[v for v in L[last] if v in (0x4600,)]
        new=L[:first]+[enc(x) for x in lines]
        new[-1]=new[-1]+tail
        new+=L[last+1:]
    else:
        tail=[0x4600] if 0x4600 in L[-1] else []
        new=[enc(spk)]+[([0x41] if k==0 else [0])+enc(x)+([0x41] if k==len(lines)-1 else []) for k,x in enumerate(lines)]
        new[-1]+=tail
        # keep a trailing empty line if JP had one
        if not L[-1] or L[-1]==[0]: new.append(L[-1])
    w=[]
    for k,l in enumerate(new):
        if k: w.append(NL)
        w+=l
    while w and w[-1]==0: w.pop()
    return w
def mkblock(w):
    n=len(w);f2=2*n;f1=0x38+f2
    hdr=b'library\0'+b'\0'*24+bytes.fromhex('06110620')+struct.pack('<HHHH',1,f1,f2,w.count(NL))+bytes.fromhex('3800')+b'\0'*10
    assert len(hdr)==0x38
    b=hdr+b''.join(struct.pack('<H',v) for v in w)+b'\0\0'
    b+=b'\0'*(-len(b)%16);return b
def build_seq(jp,code):
    r=bytearray(jp);B=endtxt.blocks(bytes(r));t0=B[0][0]
    assert len(B)==len(TXT),len(B)
    body=r[:t0];tail=b'';reloc={}
    for (i,h,j,end),(spk,ls) in zip(B,TXT):
        w=[struct.unpack_from('<H',r,q)[0] for q in range(j,end,2)]
        while w and w[-1]==0: w.pop()
        reloc[i]=t0+len(tail);tail+=mkblock(build_block(w,spk,ls))
    W=list(struct.unpack('>%dI'%(len(body)//4),body));n=0
    for k in range(2,len(W)):
        if W[k] in reloc and W[k-1]==0x3f000000 and W[k-2]==0x18: W[k]=reloc[W[k]];n+=1
    assert n==len(B),n
    # EU text box parameters (width / scale)
    REP={0x43be0000:0x43cf0000,0x42c00000:0x42c80000}
    m=0
    for k in range(1,len(W)):
        if W[k-1]==0x3f000000 and W[k] in REP and W[k-2]==0x14: W[k]=REP[W[k]];m+=1
        elif W[k]==0x3f800000 and W[k-1]==0x3f000000 and W[k-3]==0x50766c00: W[k]=0x3f4ccccd;m+=1
    print('text refs',n,'params',m)
    # end of the story: EU goes on to the credits = scene 3/14 (JP 3/16; 16 is another screen in EU and stays black), and leaves
    # the gallery with its own block; the last picture waits 10 frames before its music starts. As in every character both
    # versions have. Longer code goes after the texts, reached with a jump (0132).
    X=lambda t:[int(x,16) for x in t.split()]
    def one(pat):
        p_=X(pat);k=[i for i in range(len(W)) if W[i:i+len(p_)]==p_];assert len(k)==1,(pat,k);return k[0]
    W[one('2d053f00 3 3f000000 10 3f 0 3f 0')+3]=0xe
    k=one('11fa003f 5a 2d33133f 4 3f 17 3f 4 3f 17 1000004 2d053f00 6 3f000000 0 3f ff 3f 0 1000001');back=(k+20)*4;at=t0+len(tail)
    c=X('2c9c0000 402133f 0 1330000')+[at+15*4]+X('2d053f00 3 3f000000 11 3f ff 3f 0 1320000')+[back]+X('2d053f00 4 3f000000 0 3f 0 3f 0 1320000')+[back]
    assert c[4]==at+60 and len(c)==25
    W[k:k+2]=[0x01320000,at];tail+=struct.pack('>%dI'%len(c),*c)
    k=one('11200000 0 25');at=t0+len(tail);c=X('112c3f00 0 0 100000a 11200000 0 25 1320000')+[(k+3)*4]
    # the jump is 2 words; the third (music id) is never reached
    W[k:k+2]=[0x01320000,at];tail+=struct.pack('>%dI'%len(c),*c);tail+=b'\0'*(-len(tail)%16)
    out=bytearray(struct.pack('>%dI'%len(W),*W))+tail
    return bytes(out).replace(b'story/hak/',('story/%s/'%code).encode())
if __name__=='__main__':
    jp=open(sys.argv[1],'rb').read();s=build_seq(jp,'ts2');open(sys.argv[2],'wb').write(s);print(len(s))
    for i,h,j,end in endtxt.blocks(s): print(endtxt.dec(s,j,end))
def build(code,outdir,jpdir):
    from fpkpack import pack
    EU=EU_+'story/'
    def g(f):
        d,es=entries(f);return [(n,(decompress(d[o:o+c])[0] if c!=u else d[o:o+c]),a) for n,a,o,c,u in es]
    J={n:r for n,r,a in g(jpdir+'/story/cmn/0000.fpk')}
    seq=build_seq(J['story/hak/0000.seq'],code)
    it=g(EU+'cmn/0000.fpk');ident=struct.unpack('>I',open(EU+'cmn/0000.fpk','rb').read(4))[0]
    it=[(n,seq if n=='story/%s/0000.seq'%code else r) for n,r,a in it]
    os.makedirs(outdir+'/fpack/story/cmn',exist_ok=True);open(outdir+'/fpack/story/cmn/0000.fpk','wb').write(pack(it,ident))
    JH={n:r for n,r,a in g(jpdir+'/story/hak/0000.fpk')}
    it=g(EU+code+'/0000.fpk');ident=struct.unpack('>I',open(EU+code+'/0000.fpk','rb').read(4))[0]
    it=[(n,JH[n.replace('/%s/'%code,'/hak/')] if n.startswith('story/') else r) for n,r,a in it]
    os.makedirs(outdir+'/fpack/story/'+code,exist_ok=True);open(outdir+'/fpack/story/%s/0000.fpk'%code,'wb').write(pack(it,ident))
    print('  ending written')
