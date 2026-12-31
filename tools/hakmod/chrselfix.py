"""menu/main/chrsel.seq has 2 x 26 'switch (char id)' blocks (one set per player) without a case for id 9 (JP Hakushon, cut in EU): reuse each
id 31 ('tst', never on the ring) case as an id 9 case that does what Ken's (id 1) case does, with chr/ts2 paths."""
import struct
def fix(s,code='ts2'):
    s=bytearray(s);W=lambda a:struct.unpack_from('>I',s,a)[0]
    nj=ncp=0
    for var in (0x7fffff4c,0x7fffff4d):   # the same 26 lists for each side: player 1, player 2
        cases={}
        for a in range(8,len(s)-12,4):
            if W(a)==var and W(a-8)==0x47020000 and W(a+4) in (1,31): cases.setdefault(W(a+4),[]).append(a-8)
        c1,c31=cases[1],cases[31];assert len(c1)==len(c31)==26,(len(c1),len(c31))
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
    # second character: the EU script refuses the giants (11, 22) and also id 9; the JP one only the giants. Repeat 22 instead of 9.
    n9=0
    for a in range(40,len(s),4):
        for k in (16,20):   # compare / call form: words per test
            if W(a)==9 and W(a-k)==22 and W(a-2*k)==11: struct.pack_into('>I',s,a,22);n9+=1
    assert n9==5,n9
    return bytes(s),ncp,nj
