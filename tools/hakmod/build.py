"""Build the Hakushon Daimao mod from the player's own two discs (nothing from the game ships with this project).
python build.py <EU files/fpack> <JP files/fpack> <out mods folder> [--record]
The output is compared with expected.txt: every PC must produce the same files (online play needs it)."""
import sys,os,hashlib,tempfile,shutil,struct,runpy
H=os.path.dirname(os.path.abspath(__file__));eu,jp,out=[os.path.abspath(p) for p in sys.argv[1:4]];rec='--record' in sys.argv
# files read from the JP disc (the launcher extracts just these folders)
NEED=['chr/hak/0000.fpk','chr/hak/0100.fpk','chr/gac/0000.fpk','chrtex/hak/512.fpk','chrtex/hak/512_1.fpk','chrtex/hak/command.fpk','game/0000.fpk','menu/001/0000.fpk','menu/005/0000.fpk','menu/007/0000.fpk','story/cmn/0000.fpk','story/hak/0000.fpk',
 *('gallary/chr2d/hak/big/000%d.fpk'%i for i in range(4)),'gallary/chr2d/hak/small/0000.fpk','gallary/movie/hak/0000.fpk']
def sha(p): return hashlib.sha256(open(p,'rb').read()).hexdigest()
def tree(d): return sorted(os.path.relpath(os.path.join(a,f),d).replace(os.sep,'/') for a,_,fs in os.walk(d) for f in fs)
def main():
    # his name for the announcer: the European sound bank lacks it (mkvoice.py)
    seu,sjp=os.path.join(eu,'../snd/se/us/se_csl.whd'),os.path.join(jp,'../snd/se/se_csl.whd')
    miss=[n for n in NEED+['../snd/se/se_csl.whd'] if not os.path.exists(os.path.join(jp,n))]
    if miss: print('missing from the JP disc:',miss);return 3
    sys.path.insert(0,H);tmp=tempfile.mkdtemp(prefix='hakmod');work=out+'.tmp';shutil.rmtree(work,True)
    try:
        os.environ.update(HAK_EU=eu,HAK_JP=jp,HAK_SEQ=tmp,INV='1',OWNX=open(os.path.join(H,'ownx_v22.txt')).read().strip())
        from mdl import load
        for k,r in(('eu',eu),('jp',jp)): open(os.path.join(tmp,k+'_gac_chr_0000.seq'),'wb').write(load(os.path.join(r,'chr/gac/0000.fpk'),'chr/gac/0000.seq'))
        print('[1/2]',flush=True);sys.argv=['mkchar.py','ts2',work,'hak'];runpy.run_path(os.path.join(H,'mkchar.py'))
        print('[2/2]',flush=True);import mkending;mkending.build('ts2',work,jp)
        import mkvoice;d=os.path.join(work,'snd/se/us');os.makedirs(d,exist_ok=True)
        with open(os.path.join(d,'se_csl.whd'),'wb') as f: f.write(mkvoice.build(open(seu,'rb').read(),open(sjp,'rb').read()))
        got=['%s  %s'%(sha(os.path.join(work,f)),f) for f in tree(work)];ef=os.path.join(H,'expected.txt')
        if rec: open(ef,'w',newline='\n').write('\n'.join(got)+'\n')
        bad=set(open(ef).read().split('\n')[:-1])^set(got)
        if bad: print('unexpected result:',*sorted(bad),sep='\n  ');return 4
        # replace only our own files: other mods stay
        for f in tree(work):
            d=os.path.join(out,f);os.makedirs(os.path.dirname(d),exist_ok=True);os.replace(os.path.join(work,f),d)
        print('hakmod ok',len(got),'files');return 0
    finally: shutil.rmtree(tmp,True);shutil.rmtree(work,True)
if __name__=='__main__': sys.exit(main())
