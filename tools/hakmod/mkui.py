"""Hakushon select-screen portraits + English name for an EU slot (chrtex/us/<code>/256,512,512_1,512_r .fpk)."""
import struct,os
from PIL import Image,ImageOps
from fpk import entries
from prs import decompress
from fpkpack import pack
from tex5 import dec,enc,texs
import mkname
from paths import EU as EU_,JP as JP_
EU=EU_+'chrtex/us/'
JP=JP_+'chrtex/hak/'
def jp(f,n):
    d,es=entries(JP+f+'.fpk')
    for nn,_,o,c,u in es:
        if nn.endswith(n): return decompress(d[o:o+c])[0]
def build(code,outdir):
    p512=dec(jp('512','512.brtex'))
    r1=jp('512_1','512_1.brtex');p1a=dec(r1,0);p1b=dec(r1,1)
    name=mkname.render()
    od=outdir+'/fpack/chrtex/us/%s/'%code;os.makedirs(od,exist_ok=True)
    for f in ('256','512','512_1','512_r'):
        d,es=entries(EU+code+'/'+f+'.fpk');items=[]
        for nn,_,o,c,u in es:
            raw=decompress(d[o:o+c])[0] if c else b''
            b=nn.split('/')[-1]
            if b=='name.brtex': raw=enc(raw,name)
            elif b=='512.brtex': raw=enc(raw,p512)
            elif b=='512_r.brtex': raw=enc(raw,ImageOps.mirror(p512))
            elif b=='512_1.brtex':
                raw=enc(raw,p1a,0);_,_,W,H,_=texs(raw)[1]
                strip=Image.new('RGBA',(W,H),(0,0,0,0));strip.paste(p1b,(0,0));raw=enc(raw,strip,1)
            if code=='ts2':   # EU ts2 placeholders are Ken copies: texture names must be '<code>512', 'name_<code>' (vs.seq)
                import re as _re;raw=_re.sub(rb'(?<=[\x00-\x10])(name_)?gac(512[_0-9]*)?(?=\x00)',lambda m:(m.group(1) or b'')+code.encode()+(m.group(2) or b''),raw)
                if b.endswith('.brtex') and raw: import bdict;raw=bdict.rebuild(raw)   # names changed -> dictionary bit ids
            items.append((nn,raw))
        open(od+f+'.fpk','wb').write(pack(items,struct.unpack('>I',d[:4])[0]))
    print('  portraits + name written')
