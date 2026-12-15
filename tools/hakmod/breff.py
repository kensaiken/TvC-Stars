import struct
def table(b):
    t=0x2c;n=struct.unpack('>H',b[0x30:0x32])[0];p=0x34;out=[]
    for k in range(n):
        nl=struct.unpack('>H',b[p:p+2])[0];name=b[p+2:p+2+nl].rstrip(b'\0').decode();p+=2+nl
        off,sz=struct.unpack('>II',b[p:p+8]);p+=8
        out.append((name,t+off,sz))
    return out
