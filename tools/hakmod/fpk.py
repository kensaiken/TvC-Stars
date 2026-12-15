import struct,sys
def entries(p):
    d=open(p,'rb').read();n=struct.unpack('>I',d[4:8])[0];out=[]
    for i in range(n):
        o=0x10+i*0x30;name=d[o:o+0x20].split(b'\0')[0].decode('latin1');a,b,c,e=struct.unpack('>IIII',d[o+0x20:o+0x30])
        out.append((name,a,b,c,e))
    return d,out
if __name__=='__main__':
    for p in sys.argv[1:]:
        d,es=entries(p);print(p[-30:],len(es))
        for e in es: print('  %-32s %8x %8x %8x %8x'%e)
