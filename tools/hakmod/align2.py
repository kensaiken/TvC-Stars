import struct,difflib,os,glob
NT=int(os.environ.get('NTAB','704'))
SD='../seqall/'
def load(p):
    d=open(p,'rb').read();W=struct.unpack('>%dI'%(len(d)//4),d[:len(d)//4*4])
    i=d.find(b'chr_tbl\n');base=i+0x18;t=struct.unpack('>%dI'%NT,d[base:base+NT*4])
    return W,t
def segs(t,n):
    s=sorted(set(t));return {o:(s[k+1] if k+1<len(s) else None) for k,o in enumerate(s)}
def move_pairs(only=None):
    """yield (char, jp_words, eu_words, jp_start_word_index, eu_start_word_index) per move"""
    for jp in sorted(glob.glob(SD+'jp_*_chr_0000.seq')):
        c=jp.split('_')[1];eu=SD+'eu_%s_chr_0000.seq'%c
        if c=='hak' or not os.path.exists(eu) or (only and c!=only): continue
        A,ta=load(jp);B,tb=load(eu);sa=segs(ta,len(A));sb=segs(tb,len(B));done=set()
        for k in range(306):
            a0,b0=ta[k],tb[k]
            if a0 in done: continue
            done.add(a0);a1=sa[a0];b1=sb[b0]
            if a1 is None or b1 is None: continue
            yield c,A[a0//4:a1//4],B[b0//4:b1//4],a0//4,b0//4
