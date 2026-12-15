"""Hide Hakushon's alternate face meshes (laugh / Angry_lip and W_/W2_ variants) by default in an MDL0:
clear the bone 'visible' flag. The game turns them on explicitly when the face changes (f_8015CBB0)."""
import struct
NAMES=[b'laugh',b'W_laugh',b'W2_laugh',b'Angry_lip',b'W_Angry_lip',b'W2_Angry_lip']
def hide(raw):
    b=bytearray(raw);n=0
    mdl=b.find(b'MDL0')
    while mdl>=0:
        size=struct.unpack_from('>I',b,mdl+4)[0]
        for p in range(mdl,mdl+size-0x20,4):
            if struct.unpack_from('>i',b,p+4)[0]!=mdl-p: continue      # bone: +4 = offset to MDL0 header
            no=struct.unpack_from('>i',b,p+8)[0];q=p+no
            if not(0<q<len(b)) : continue
            ln=struct.unpack_from('>I',b,q-4)[0] if q>=4 else 0
            nm=bytes(b[q:q+ln]) if 0<ln<40 else b''
            if nm in NAMES:
                fl=struct.unpack_from('>I',b,p+0x14)[0]
                if fl&0x100: struct.pack_into('>I',b,p+0x14,fl&~0x100);n+=1
        mdl=b.find(b'MDL0',mdl+4)
    return bytes(b),n
