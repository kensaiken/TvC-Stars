"""Announcer's name of Hakushon Daimao on the character select. The European disc keeps his sound cues (29 and 59) but not the
sample they play: number 29 of snd/se/us/se_csl.whd. It is copied from the Japanese bank (snd/se/se_csl.whd).
usage: mkvoice.py <EU se_csl.whd> <JP se_csl.whd> <out>
.whd: offsets of PROG, SPLT (note -> sample), SMPL (sample table) and DPK (ADPCM data, then table + 70-byte DSP headers)."""
import struct,sys
N=29
U=struct.unpack_from
def sections(w):
    h=U('>4I',w,0);dp=h[3];n,sz=U('>2I',w,dp+4)
    return h,w[h[1]:h[2]],w[h[2]:dp],w[dp:dp+sz],w[dp+sz:],n
def hdr(tab,n,i):
    o=U('>%dI'%n,tab,0)[i];return tab[o:o+0x46] if o else None
def build(eu,jp):
    h,sp,sm,au,tab,n=sections(eu);_,_,_,jau,jtab,jn=sections(jp)
    r=hdr(jtab,jn,N)
    if hdr(tab,n,N) or not r:raise SystemExit('mkvoice: unexpected sound bank')
    end,st=U('>2I',r,16)
    a,b=st>>4<<3,(end>>1)+1                      # nibble addresses -> bytes, from the frame that holds the start
    raw=jau[16+a:16+b]
    body=au[16:];body+=bytes(-len(body)%8);p=len(body)*2
    au=au[:16]+body+raw;au=au[:8]+struct.pack('>I',len(au))+au[12:]
    r=r[:16]+struct.pack('>2I',end-a*2+p,st-a*2+p)+r[24:]
    tab=tab[:4*N]+struct.pack('>I',len(tab))+tab[4*N+4:]+r
    # note 29 -> sample 29, like its neighbours, in order
    k=U('>I',sp,4)[0];e=[sp[16+i*20:36+i*20] for i in range(k)];src=next(x for x in e if x[9]==N-1)
    new=src[:9]+bytes((N,0,N))+src[12:16]+bytes((N,))+src[17:]
    assert src[9]==src[11]==src[16]==N-1 and all(x[9]!=N for x in e)
    e.append(new);e.sort(key=lambda x:x[9]);sp=sp[:4]+struct.pack('>I',k+1)+sp[8:16]+b''.join(e);sp+=bytes(-len(sp)%16)
    # sample table (offsets count from its first entry): a copy of 28's record
    base=U('>I',sm,8)[0];t=list(U('>%dI'%U('>I',sm,4)[0],sm,base));assert not t[N]
    s=sm[base+t[N-1]:base+t[N-1]+16];assert U('>H',s,0)[0]==N-1 and U('>I',s,4)[0]==N-1
    sm+=bytes(-len(sm)%16);t[N]=len(sm)-base;sm=sm[:base]+struct.pack('>%dI'%len(t),*t)+sm[base+4*len(t):]+struct.pack('>HHI',N,0,N)+s[8:]
    o2=h[1]+len(sp);o3=o2+len(sm)
    return struct.pack('>4I',h[0],h[1],o2,o3)+eu[16:h[1]]+sp+sm+au+tab
if __name__=='__main__':
    open(sys.argv[3],'wb').write(build(open(sys.argv[1],'rb').read(),open(sys.argv[2],'rb').read()))
