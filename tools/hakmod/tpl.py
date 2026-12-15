import struct
from PIL import Image
from tex5 import c2rgba
def u8files(raw):
    root=struct.unpack_from('>I',raw,4)[0];n=struct.unpack_from('>I',raw,root+8)[0];st=root+n*12;out={}
    for i in range(n):
        w=struct.unpack_from('>I',raw,root+i*12)[0];a,b=struct.unpack_from('>II',raw,root+i*12+4)
        if not w>>24: out[raw[st+(w&0xffffff):raw.index(b'\0',st+(w&0xffffff))].decode()]=(a,b)
    return out
def tplinfo(t):
    n,to=struct.unpack_from('>II',t,4);out=[]
    for k in range(n):
        io,po=struct.unpack_from('>II',t,to+8*k);H,W,fmt,do=struct.unpack_from('>HHII',t,io)
        out.append((W,H,fmt,do,po))
    return out
def i4(v): return v*17
def decode(t,k=0):
    W,H,fmt,o,po=tplinfo(t)[k];im=Image.new('RGBA',(W,H));px=im.load()
    if fmt==5:
        for by in range(0,H,4):
            for bx in range(0,W,4):
                for y in range(4):
                    for x in range(4):
                        v=struct.unpack_from('>H',t,o)[0];o+=2
                        if bx+x<W and by+y<H: px[bx+x,by+y]=c2rgba(v)
    elif fmt==3:  # IA8
        for by in range(0,H,4):
            for bx in range(0,W,4):
                for y in range(4):
                    for x in range(4):
                        a,i=t[o],t[o+1];o+=2
                        if bx+x<W and by+y<H: px[bx+x,by+y]=(i,i,i,a)
    elif fmt==2:  # IA4
        for by in range(0,H,4):
            for bx in range(0,W,8):
                for y in range(4):
                    for x in range(8):
                        v=t[o];o+=1
                        if bx+x<W and by+y<H: px[bx+x,by+y]=(i4(v&15),)*3+(i4(v>>4),)
    elif fmt==14:  # CMPR
        def c565(v): return ((v>>11)*255//31,((v>>5)&63)*255//63,(v&31)*255//31)
        for by in range(0,H,8):
            for bx in range(0,W,8):
                for sy in (0,4):
                    for sx in (0,4):
                        a,b=struct.unpack_from('>HH',t,o);ca,cb=c565(a),c565(b)
                        if a>b: pal=[ca+(255,),cb+(255,),tuple((2*x+y)//3 for x,y in zip(ca,cb))+(255,),tuple((x+2*y)//3 for x,y in zip(ca,cb))+(255,)]
                        else: pal=[ca+(255,),cb+(255,),tuple((x+y)//2 for x,y in zip(ca,cb))+(255,),(0,0,0,0)]
                        bits=struct.unpack_from('>I',t,o+4)[0];o+=8
                        for y in range(4):
                            for x in range(4):
                                X,Y=bx+sx+x,by+sy+y;v=(bits>>(30-2*(y*4+x)))&3
                                if X<W and Y<H: px[X,Y]=pal[v]
    elif fmt==6:
        for by in range(0,H,4):
            for bx in range(0,W,4):
                for i in range(16):
                    x,y=i%4,i//4;a,r=t[o+2*i],t[o+2*i+1];g,b=t[o+32+2*i],t[o+33+2*i]
                    if bx+x<W and by+y<H: px[bx+x,by+y]=(r,g,b,a)
                o+=64
    elif fmt in (8,9):
        cnt,_,_,pf,pd=struct.unpack_from('>HBBII',t,po)
        def pc(v):
            if pf==2: return c2rgba(v)
            if pf==1: r=(v>>11)*255//31;g=((v>>5)&63)*255//63;b=(v&31)*255//31;return (r,g,b,255)
            return (v&255,v&255,v&255,v>>8)
        pal=[pc(struct.unpack_from('>H',t,pd+2*i)[0]) for i in range(cnt)]
        bw=8;bh=4 if fmt==9 else 8
        for by in range(0,H,bh):
            for bx in range(0,W,8):
                for y in range(bh):
                    for x in range(8):
                        if fmt==9: v=t[o];o+=1
                        else:
                            v=(t[o+x//2]>>(4 if x%2==0 else 0))&15
                            if x==7: o+=4
                        if bx+x<W and by+y<H: px[bx+x,by+y]=pal[v] if v<cnt else (255,0,255,255)
    else: raise Exception('fmt %d'%fmt)
    return im
