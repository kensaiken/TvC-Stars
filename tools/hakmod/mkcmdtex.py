"""Build Hakushon's English command-list texture (CI8 310x248, 8 rows of 31 px) into the JP brtex/brplt containers."""
import struct,sys
from PIL import Image
import art
SP=['Somehow Slip','Usual Magic','Sudden Tackle','Suck It Up','A Little Overboard']
HY=['Full-Blown Rampage','Way Overboard','Suck It All Up']
W,H=310,248
def render():
    return art.img('cmdlist')
def rgb5a3(c):
    r,g,b,a=c
    if a>=224: return 0x8000|((r>>3)<<10)|((g>>3)<<5)|(b>>3)
    return ((a>>5)<<12)|((r>>4)<<8)|((g>>4)<<4)|(b>>4)
def build(tex_in,plt_in,tex_out,plt_out,png=None):
    im=render()
    if png:
        bg=Image.new('RGBA',im.size,(40,40,60,255));bg.alpha_composite(im);bg.convert('RGB').resize((W*3,H*3),Image.NEAREST).save(png)
    t=bytearray(open(tex_in,'rb').read());p=bytearray(open(plt_in,'rb').read())
    i=t.find(b'TEX0');do=struct.unpack_from('>I',t,i+0x10)[0]
    j=p.find(b'PLT0');n=(struct.unpack_from('>I',p,j+4)[0]-64)//2
    # palette: index 0 transparent, rest from quantizing premultiplied colors with alpha
    q=im.quantize(colors=n-1,method=Image.Quantize.FASTOCTREE)
    qp=q.getpalette()[:3*(n-1)]
    # map each pixel to nearest palette entry in RGBA (alpha matters): build palette as list of RGBA from cluster means
    import collections
    acc=collections.defaultdict(lambda:[0,0,0,0,0]);px=im.load();qi=q.load()
    for y in range(H):
        for x in range(W):
            r,g,b,a=px[x,y]
            if a==0: continue
            s=acc[qi[x,y]];s[0]+=r;s[1]+=g;s[2]+=b;s[3]+=a;s[4]+=1
    keys=sorted(acc);pal=[(0,0,0,0)]+[tuple(v//acc[k][4] for v in acc[k][:4]) for k in keys]
    idx={k:i+1 for i,k in enumerate(keys)}
    for k in range(n): struct.pack_into('>H',p,j+64+2*k,rgb5a3(pal[k]) if k<len(pal) else 0)
    PW=(W+7)//8*8;o=i+do
    for by in range(0,H,4):
        for bx in range(0,PW,8):
            for y in range(4):
                for x in range(8):
                    X,Y=bx+x,by+y;v=0
                    if X<W and Y<H and px[X,Y][3]>0: v=idx[qi[X,Y]]
                    t[o]=v;o+=1
    open(tex_out,'wb').write(t);open(plt_out,'wb').write(p)
if __name__=='__main__': build(*sys.argv[1:6])
