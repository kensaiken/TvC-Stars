import struct
def tab(b,t=0x60):
    n=struct.unpack('>H',b[t+4:t+6])[0];p=t+8;out=[]
    for k in range(n):
        nl=struct.unpack('>H',b[p:p+2])[0];name=b[p+2:p+2+nl].rstrip(b'\0').decode();po=p+2+nl
        off,sz=struct.unpack('>II',b[po:po+8]);out.append((name,t+off,sz,po));p=po+8
    return out
