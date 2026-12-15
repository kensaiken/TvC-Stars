import struct,sys
from fpk import entries
from prs import decompress
def load(fpk,name):
    d,es=entries(fpk)
    for n,_,o,c,u in es:
        if n==name: return decompress(d[o:o+c])[0]
def mdls(b):
    out=[];p=0
    while True:
        i=b.find(b'MDL0',p)
        if i<0: return out
        out.append(i);p=i+4
def group(b,a):
    tot,n=struct.unpack('>II',b[a:a+8]);r=[]
    for k in range(n):
        e=a+8+16*(k+1);_,_,_,_,no,do=struct.unpack('>HHHHii',b[e:e+16])
        r.append((b[a+no:a+no+40].split(b'\0')[0].decode('latin1'),a+do))
    return r
if __name__=='__main__':
    b=load(sys.argv[1],sys.argv[2])
    for i in mdls(b):
        ver=struct.unpack('>I',b[i+8:i+12])[0]
        if ver!=11: continue
        secs=struct.unpack('>14I',b[i+16:i+72])
        nm=b[i+struct.unpack('>i',b[i+0x14+56:i+0x18+56])[0]:][:0]
        print('MDL0 @',hex(i))
        for k,lab in ((1,'bones'),(8,'mats'),(10,'objs')):
            if secs[k]: print(' ',lab,[n for n,_ in group(b,i+secs[k])])
