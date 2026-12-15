"""menu/main/chrsel.seq has 26 'switch (char id)' blocks without a case for id 9 (JP Hakushon, cut in EU): reuse each
id 31 ('tst', never on the ring) case as an id 9 case that does what Ken's (id 1) case does, with chr/ts2 paths."""
import struct
def fix(s,code='ts2'):
    s=bytearray(s);W=lambda a:struct.unpack_from('>I',s,a)[0]
    cases={}
    for a in range(8,len(s)-12,4):
        if W(a)==0x7fffff4c and W(a-8)==0x47020000 and W(a+4) in (1,31): cases.setdefault(W(a+4),[]).append(a-8)
    c1,c31=cases[1],cases[31];assert len(c1)==len(c31)==26,(len(c1),len(c31))
    nj=ncp=0
    for a1,a31 in zip(c1,c31):
        b1,e1=a1+16,W(a1+4);b31,e31=a31+16,W(a31+4)
        if e1==0 or e1<b1: e1=b1+ (len(s)-b1)   # last case: no next
        body=bytes(s[b1:e1]);has=b'gac' in body
        if e31>b31 and e31-b31>=len(body):
            s[b31:b31+len(body)]=body.replace(b'gac',code.encode());ncp+=1
        else:
            assert not has,('ken case with names does not fit',hex(a1))
            struct.pack_into('>II',s,b31,0x01320000,b1);nj+=1
        struct.pack_into('>I',s,a31+12,9)
    return bytes(s),ncp,nj
