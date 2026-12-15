"""Character illustrations (select, versus, win screens) at higher resolution, made on the player's PC from their own disc.
python hdart.py <files/fpack> <mods folder or -> <realesrgan folder> <out folder> [char ...]
Every 512 px illustration is upscaled with Real-ESRGAN (anime model) and saved as a Dolphin-format HD texture, which the game
loads from textures\\ instead of the original. Already made ones are kept. Nothing from the game ships with this project."""
import sys,os,struct,subprocess,tempfile,shutil
H=os.path.dirname(os.path.abspath(__file__));sys.path.insert(0,os.path.join(H,'hakmod'))
from PIL import Image,ImageFilter
from fpk import entries
from prs import decompress
from texnames import texlist
OUT=3   # final size = original x OUT (upscaled x4, then reduced)
M=(1<<64)-1;P1,P2,P3,P4,P5=11400714785074694791,14029467366897019727,1609587929392839161,9650029242287828579,2870177450012600261
def xxh64(b):
    n=len(b);v=[(P1+P2)&M,P2,0,(-P1)&M];k=n//32*4;W=struct.unpack_from('<%dQ'%k,b);assert n%32==0 and n
    a,c,d,e=v
    for i in range(0,k,4):
        a=(a+W[i]*P2)&M;a=((a<<31|a>>33)*P1)&M;c=(c+W[i+1]*P2)&M;c=((c<<31|c>>33)*P1)&M
        d=(d+W[i+2]*P2)&M;d=((d<<31|d>>33)*P1)&M;e=(e+W[i+3]*P2)&M;e=((e<<31|e>>33)*P1)&M
    r=lambda x,s:(x<<s|x>>(64-s))&M
    h=(r(a,1)+r(c,7)+r(d,12)+r(e,18))&M
    for x in(a,c,d,e): q=(x*P2)&M;q=(r(q,31)*P1)&M;h=((h^q)*P1+P4)&M
    h=(h+n)&M;h=((h^h>>33)*P2)&M;h=((h^h>>29)*P3)&M;return h^h>>32
LUT=[((v>>10&31)*255//31,(v>>5&31)*255//31,(v&31)*255//31,255) if v&0x8000 else ((v>>8&15)*17,(v>>4&15)*17,(v&15)*17,(v>>12&7)*255//7) for v in range(65536)]
def dec(raw,o,W,Ht):   # RGB5A3, 4x4 blocks
    V=struct.unpack_from('>%dH'%(W*Ht),raw,o);px=[None]*(W*Ht);i=0
    for by in range(0,Ht,4):
        for bx in range(0,W,4):
            for y in range(4):
                q=(by+y)*W+bx;px[q:q+4]=[LUT[v] for v in V[i:i+4]];i+=4
    im=Image.new('RGBA',(W,Ht));im.putdata(px);return im
def bleed(im):   # give transparent pixels the colour of their neighbours: no dark fringe after scaling
    base=im.copy();out=im.copy()
    for r in(1,2,4,8,16,32):
        pm=Image.new('RGBa',im.size);pm=base.convert('RGBa').filter(ImageFilter.BoxBlur(r)).convert('RGBA')
        solid=pm.getchannel('A').point(lambda a:255 if a>0 else 0);pm.putalpha(solid);pm.alpha_composite(out.copy() if r==1 else out);out=pm
    bg=Image.new('RGBA',im.size,(128,128,128,255));bg.alpha_composite(out);return bg.convert('RGB')
def main():
    fp,mods,gan,out=sys.argv[1:5];only=set(sys.argv[5:]);base=os.path.join(fp,'chrtex','us');jobs={}
    for c in sorted(os.listdir(base)):
        if only and c not in only: continue
        for f in('512.fpk','512_1.fpk','512_r.fpk'):
            p=os.path.join(mods,'fpack','chrtex','us',c,f) if mods!='-' else ''
            if not os.path.isfile(p): p=os.path.join(base,c,f)
            if not os.path.isfile(p): continue
            d,es=entries(p)
            for n,_,o,k,u in es:
                if not k or not os.path.basename(n).startswith('512') or not n.endswith('.brtex'): continue
                r=decompress(d[o:o+k])[0];T=[t for t in texlist(r) if t[5]==5 and t[4]==512]
                if not T or T[0][3]!=512: continue
                names=['tex1_%dx%d_%016x_5'%(t[3],t[4],xxh64(r[t[2]:t[2]+t[3]*t[4]*2])) for t in T]
                if all(os.path.isfile(os.path.join(out,x+'.png')) for x in names) : continue
                jobs.setdefault(tuple(names),(r,T,c+'_'+f[:-4]))
    print('illustrations to make:',len(jobs),flush=True)
    if not jobs: return 0
    os.makedirs(out,exist_ok=True);tmp=tempfile.mkdtemp(prefix='hdart');a,b=os.path.join(tmp,'in'),os.path.join(tmp,'out');os.mkdir(a);os.mkdir(b)
    try:
        L=list(jobs.items())
        for i,(names,(r,T,tag)) in enumerate(L):   # parts of one picture are scaled together: no seam
            W=sum(t[3] for t in T);im=Image.new('RGBA',(W,512));x=0
            for t in T: im.paste(dec(r,t[2],t[3],512),(x,0));x+=t[3]
            bleed(im).save(os.path.join(a,'%03dc.png'%i));im.getchannel('A').convert('RGB').save(os.path.join(a,'%03da.png'%i))
            if i%10==9: print(i+1,'/',len(L),flush=True)
        subprocess.run([os.path.join(gan,'realesrgan-ncnn-vulkan.exe'),'-i',a,'-o',b,'-n','realesr-animevideov3','-s','4','-m',os.path.join(gan,'models')],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        made=0
        for i,(names,(r,T,tag)) in enumerate(L):
            c,al=(os.path.join(b,'%03d%s.png'%(i,k)) for k in 'ca')
            if not os.path.isfile(c) or not os.path.isfile(al): continue
            W=sum(t[3] for t in T);im=Image.open(c).convert('RGB');A=Image.open(al).convert('L');im.putalpha(A.point(lambda v:0 if v<6 else 255 if v>249 else v))
            im=im.resize((W*OUT,512*OUT),Image.LANCZOS);x=0
            for nm,t in zip(names,T):
                im.crop((x*OUT,0,(x+t[3])*OUT,512*OUT)).save(os.path.join(out,'~tmp.png'),compress_level=3);os.replace(os.path.join(out,'~tmp.png'),os.path.join(out,nm+'.png'));x+=t[3]
            made+=1
        print('hdart ok',made,'/',len(L),flush=True);return 0 if made==len(L) else 5
    finally: shutil.rmtree(tmp,True)
if __name__=='__main__': sys.exit(main())
