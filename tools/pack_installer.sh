#!/bin/sh
# Builds the one-file installer: stub (tools/instalador.cpp) + zip {herramientas, fuente, LEEME, Mejorar_videos} + signature + trailer.
# usage: tools/pack_installer.sh <herramientas_dir> <out.exe>      (run from the repo root; needs clang++ and python)
set -e
HT="$1"; OUTEXE="$2"; [ -d "$HT" ] && [ -n "$OUTEXE" ] || { echo "usage: $0 <herramientas_dir> <out.exe>"; exit 1; }
TMP=$(mktemp -d); R="$TMP/TvC Stars"; mkdir -p "$R"
sh tools/pack_src.sh "$R/fuente" >/dev/null
cp paquete/LEEME.txt paquete/Mejorar_videos.bat "$R/"
windres res/tvc.rc -O coff -o "$TMP/icon.o"
clang++ -std=c++17 -O2 -municode -mwindows tools/instalador.cpp "$TMP/icon.o" -o "$TMP/stub.exe" -lgdiplus -lole32 -lshell32 -lwinhttp -ldwmapi -luuid -lshcore -lbcrypt -static
python - "$TMP" "$HT" "$OUTEXE" <<'PY'
import os,sys,zipfile,struct,shutil
tmp,ht,out=sys.argv[1:4];root=os.path.join(tmp,'TvC Stars');n=0
z=os.path.join(tmp,'p.zip')
# not needed to build, and the longest paths of the package (Windows stops at 260 characters in all)
import re
SKIP=re.compile(r'__pycache__|/site-packages/pip|\.dist-info/sboms/|/share/cmake-[^/]*/(Help/|Modules/Platform/Linker/WindowsKernel)|/CMakeExtraGen|/c\+\+/v1/__cxx03/|/toolchain/lib/cmake/|-mingw32/lib/cmake/')
kept=[]
with zipfile.ZipFile(z,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as f:
    for base,arc in((root,'TvC Stars'),(ht,'TvC Stars/herramientas')):
        for d,_,fs in os.walk(base):
            for x in fs:
                p=os.path.join(d,x);a=arc+'/'+os.path.relpath(p,base).replace(os.sep,'/')
                if SKIP.search(a): continue
                f.write(p,a);kept.append(a);n+=1
with open(out,'wb') as o:
    o.write(open(os.path.join(tmp,'stub.exe'),'rb').read());off=o.tell()
    with open(z,'rb') as i: shutil.copyfileobj(i,o,1<<20)
# our signature over everything so far (the stub refuses to install without it), then the trailer
sys.path.insert(0,'tools');import firmar
sig=firmar.sign(out)
with open(out,'ab') as o: o.write(sig+struct.pack('<QII',off,n,0x53435654))
m=max(kept,key=len);print('longest path:',len(m)-len('TvC Stars/'),m)
print(out,os.path.getsize(out)//1048576,'MB,',n,'files')
# SHA256SUMS.txt next to the installer: upload it with every GitHub release (the launcher checks itself and its downloads against it)
import hashlib
def h(p,lim=None):
    d=hashlib.sha256();f=open(p,'rb');left=lim
    while left is None or left>0:
        b=f.read(1<<20 if left is None else min(1<<20,left))
        if not b: break
        d.update(b)
        if left is not None: left-=len(b)
    return d.hexdigest()
sp=os.path.join(os.path.dirname(os.path.abspath(out)),'SHA256SUMS.txt')
open(sp,'w',newline='\n').write('%s  %s\n%s  TvC Stars Setup.exe\n'%(h(out),os.path.basename(out),h(out,off)))
open(sp+'.sig','w',newline='\n').write(firmar.sign(sp).hex()+'\n')   # upload it too: launchers >= 0.5.3 refuse an unsigned list
print(sp,'+ .sig')
PY
rm -rf "$TMP"
