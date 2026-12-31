"""Signature of the official releases: ECDSA P-256 / SHA-256, raw r||s (64 bytes). Needs openssl in PATH.
The private key never goes in the repository: %USERPROFILE%\\.tvc_stars\\firma.pem (or the TVC_SIGN_KEY variable).
python tools/firmar.py new            create the key (never overwrites) and write tools/firma_publica.h
python tools/firmar.py sign <file>    print the signature of a file in hex"""
import os,sys,subprocess
KEY=os.environ.get('TVC_SIGN_KEY') or os.path.join(os.path.expanduser('~'),'.tvc_stars','firma.pem')
HDR=os.path.join(os.path.dirname(os.path.abspath(__file__)),'firma_publica.h')
def ossl(*a): return subprocess.run(['openssl',*a],check=True,capture_output=True).stdout
def public(): return ossl('ec','-in',KEY,'-pubout','-outform','DER')[-64:]
def sign(path):
    if public().hex() not in open(HDR).read(): raise SystemExit('the private key does not match tools/firma_publica.h')
    d=ossl('dgst','-sha256','-sign',KEY,path);p=2 if d[1]<0x80 else 3;out=b''   # DER SEQUENCE {INTEGER r, INTEGER s}
    for _ in range(2):
        assert d[p]==2;n=d[p+1];out+=int.from_bytes(d[p+2:p+2+n],'big').to_bytes(32,'big');p+=2+n
    return out
if __name__=='__main__':
    if sys.argv[1]=='new':
        if os.path.exists(KEY): raise SystemExit('the key already exists: '+KEY)
        os.makedirs(os.path.dirname(KEY),exist_ok=True);ossl('ecparam','-name','prime256v1','-genkey','-noout','-out',KEY)
        open(HDR,'w',newline='\n').write('// Public key (P-256, X||Y) of the official TvC Stars releases; made by tools/firmar.py. A fork needs its own.\n#pragma once\nstatic const char FIRMA_PUB[] = "%s";\n'%public().hex());print(KEY)
    else: print(sign(sys.argv[2]).hex())
