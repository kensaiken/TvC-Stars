"""Hand patches applied to the generated code after emit.py. usage: postpatch.py gendir"""
import sys,os,re,glob
G=sys.argv[1]
STUB=['801C4DC0','801CF244','80242440','80242608']           # hardware init / busy-wait loops not needed on PC
ALIAS=['8003CCC4','80040B1C','80142524','8016AC2C','8016BB90','8016C774','8016DD5C','80171678','80172FF0']   # switches on char id (mods/chr_alias.txt, runtime/ios.c)
ALIAS9=['8004D0E8','8004D900','80055FE4','801415BC']   # explicit 'char id == 9' (Hakushon) checks
NAMEFN=['8004C314','8004C340','8004C36C','8004C440','8004C514','8004C5CC','8004CEF4','8004CF70','8004CFEC','8004D0E8']   # face/eye/mouth name builders: use the aliased char name
HLE={'80242FC0':'hle_OSSaveContext','80243040':'hle_OSLoadContext'}
def body_re(a):return re.compile(r'void f_%s\(Ctx\*c\)\{g_lastfn=0x%su;\n.*?\nrt_fallthrough\(c,0x[0-9A-F]+u\);return;\n\}'%(a,a),re.S)
for fn in sorted(glob.glob(os.path.join(G,'rc_*.c'))):
    s=open(fn).read();o=s
    for a in STUB:s=body_re(a).sub('void f_%s(Ctx*c){}'%a,s)
    for a,h in HLE.items():s=body_re(a).sub('void %s(Ctx*c);\nvoid f_%s(Ctx*c){%s(c);}'%(h,a,h),s)
    k='if(c->cr[2]){POLL;goto L_8024A520;}'
    if k in s:s='void rt_idle(void);\n'+s.replace(k,'if(c->cr[2]){if(!g_irq)rt_idle();POLL;goto L_8024A520;}')
    for a in ALIAS:
        m=body_re(a).search(s)
        if m and 'rt_chr_alias' not in m.group(0):
            b=re.sub(r'(c->r\[(\d+)\]=ld32\(c->r\[\d+\]\+20\);)(\nL_[0-9A-F]+:\nc->r\[0\]=c->r\[\2\]\+-3;)',r'\1c->r[\2]=rt_chr_alias(c->r[\2]);\3',m.group(0))
            s=s[:m.start()]+b+s[m.end():]
            if 'rt_chr_alias(unsigned)' not in s:s='unsigned rt_chr_alias(unsigned);\n'+s
    for a in ALIAS9:
        m=body_re(a).search(s)
        if m and 'rt_chr_alias' not in m.group(0):
            b=re.sub(r'(c->r\[(\d+)\]=ld32\(c->r\[\d+\]\+20\);)((?:\nL_[0-9A-F]+:\nc->r\[\d+\]=0\+1;)?\nL_[0-9A-F]+:\ncmpu\(c,0,c->r\[\2\],9u\);)',r'\1c->r[\2]=rt_chr_alias(c->r[\2]);\3',m.group(0),count=1)
            s=s[:m.start()]+b+s[m.end():]
            if 'rt_chr_alias(unsigned)' not in s:s='unsigned rt_chr_alias(unsigned);\n'+s
    for a in NAMEFN:
        m=body_re(a).search(s)
        if not m or 'rt_chr_namep(c' in m.group(0): continue
        L=m.group(0).split('\n');k=0
        for i,l in enumerate(L):
            q=re.match(r'c->r\[(\d+)\]=ld32\(c->r\[(\d+)\]\+c->r\[(\d+)\]\);$',l)
            if q and any('c->r[%s]=c->r[%s]+-27376;'%(q.group(2),q.group(2)) in x for x in L[max(0,i-40):i]):
                L[i]='c->r[%s]=rt_chr_namep(c->r[%s]>>2,ld32(c->r[%s]+c->r[%s]));'%(q.group(1),q.group(3),q.group(2),q.group(3));k+=1
        s=s[:m.start()]+'\n'.join(L)+s[m.end():]
        if 'unsigned rt_chr_namep' not in s:s='unsigned rt_chr_namep(unsigned,unsigned);\n'+s
    # stale model handle in joint lookup (f_800A9468): return 'joint not found' instead of OSPanic
    for fn_,old_,new_ in (
        ('void f_800A9468(Ctx*c){g_lastfn=0x800A9468u;','c->lr=0x800A94A8u;f_80094B80(c);',
         '{extern int g_soft,g_softfail;g_soft=1;g_softfail=0;c->lr=0x800A94A8u;f_80094B80(c);g_soft=0;if(g_softfail){c->r[3]=0;goto L_800A94B8;}}'),
        ('void f_80094B80(Ctx*c){g_lastfn=0x80094B80u;','c->lr=0x80094BACu;f_80091F0C(c);',
         '{extern int g_softfail;if(!g_softfail){c->lr=0x80094BACu;f_80091F0C(c);}}'),
        ('void f_800AB528(Ctx*c){g_lastfn=0x800AB528u;','c->lr=0x800AB574u;f_80094F0C(c);',
         '{extern int g_soft,g_softfail;g_soft=1;g_softfail=0;c->lr=0x800AB574u;f_80094F0C(c);g_soft=0;if(g_softfail){c->r[3]=0;goto L_800ABA04;}}'),
        ('void f_800AB528(Ctx*c){g_lastfn=0x800AB528u;','c->lr=0x800AB59Cu;f_80094F0C(c);',
         '{extern int g_soft,g_softfail;g_soft=1;g_softfail=0;c->lr=0x800AB59Cu;f_80094F0C(c);g_soft=0;if(g_softfail){c->r[3]=0;goto L_800ABA04;}}'),
        ('void f_8008B0F8(Ctx*c){g_lastfn=0x8008B0F8u;','c->lr=0x8008B164u;f_802D5714(c);',
         '{extern int g_soft,g_softfail;if(g_soft){g_softfail=1;}else{c->lr=0x8008B164u;f_802D5714(c);}}')):
        i_=s.find(fn_)
        if i_>=0 and old_ in s[i_:s.find('\n}\n',i_)] and new_ not in s[i_:s.find('\n}\n',i_)]:
            j_=s.find('\n}\n',i_);s=s[:i_]+s[i_:j_].replace(old_,new_,1)+s[j_:]
    # timer wheel insert (f_80156740): a float delay (e.g. -1.0f = BF800000) indexes outside the 30-slot ring -> clamp
    kw='L_80156784:\nc->r[3]=0+0x88890000u;\n'
    if kw in s and 'c->r[28]>0x00FFFFFFu' not in s:s=s.replace(kw,'L_80156784:\nif((int32_t)c->r[28]<0||c->r[28]>0x00FFFFFFu){c->r[28]=0;}\nc->r[3]=0+0x88890000u;\n',1)
    # select screen: aliased char (Hakushon) has several lip meshes (Default/laugh/Angry_lip/damage); the face op never
    # runs there, so apply face group 7 (default) right after mesh-group setup f_8003CCC4
    kh='void f_8003CCC4(Ctx*c){g_lastfn=0x8003CCC4u;'
    if kh in s and 'f_8003CCC4_body' not in s:
        s=s.replace(kh,'void f_8003CCC4_body(Ctx*c);void f_80040B1C(Ctx*c);int rt_chr_modded(unsigned);'
          +'void f_8003CCC4(Ctx*c){uint32_t o=c->r[3];f_8003CCC4_body(c);'
          +'if(o&&rt_chr_modded(ld32(o+20))){Ctx s=*c;c->r[3]=o;c->r[4]=7;c->r[5]=0;c->r[6]=1;c->lr=0x8003CCC8u;f_80040B1C(c);uint32_t r3=s.r[3];*c=s;c->r[3]=r3;}}'
          +'void f_8003CCC4_body(Ctx*c){g_lastfn=0x8003CCC4u;',1)
    k9='void f_800F59EC(Ctx*c){g_lastfn=0x800F59ECu;'   # chr op group 0x3f: remember last op word for crash log
    if k9 in s and 'g_chrop' not in s:s=s.replace(k9,k9+'{extern uint32_t g_chrop,g_chrobj;g_chrop=c->r[5];g_chrobj=c->r[3];}',1)
    k8='void f_8016842C(Ctx*c){g_lastfn=0x8016842Cu;'   # remember last eft/chr op word for panic log
    if k8 in s and 'g_eftop' not in s:s=s.replace(k8,k8+'{extern uint32_t g_eftop,g_eftobj;g_eftop=c->r[5];g_eftobj=c->r[3];}',1)
    # select ring builder (script op, 0x801033A8): skips list entry 8 (= id 9, JP Hakushon / EU 'ts2'); a mod can fill that id
    s,n_=re.subn(r'(cmps\(c,0,\(int32_t\)c->r\[3\],)8(\);\nL_[0-9A-F]+:\nif\(c->cr\[2\]\)\{goto (L_[0-9A-F]+);\}\nL_[0-9A-F]+:\ncmps\(c,0,\(int32_t\)c->r\[3\],30\);)',
                 r'\1rt_ring_skip9()\2',s)
    if n_ and 'int rt_ring_skip9(void);' not in s:s='int rt_ring_skip9(void);\n'+s
    # save-flag getters (bitset A at state+684, B at state+716): runtime can force flags (unlock-all option, runtime/ios.c rt_flag_get)
    for a_,set_ in (('80060CE4',0),('80060DDC',1)):
        m=body_re(a_).search(s)
        if m and 'rt_flag_get' not in m.group(0):
            b=m.group(0).replace('g_lastfn=0x%su;\n'%a_,'g_lastfn=0x%su;uint32_t fl_=c->r[3];\n'%a_,1)
            b=b.replace('c->r[3]=c->r[3]&c->r[0];','c->r[3]=c->r[3]&c->r[0];{unsigned rt_flag_get(unsigned,unsigned,unsigned);c->r[3]=rt_flag_get(%d,fl_,c->r[3]);}'%set_,1)
            assert 'rt_flag_get' in b,a_
            s=s[:m.start()]+b+s[m.end():]
    kt='void f_8013809C(Ctx*c){g_lastfn=0x8013809Cu;'   # a message takes its text (r5): translated copy (runtime/trad.c)
    if kt in s and 'rt_text' not in s:s=s.replace(kt,'uint32_t rt_text(uint32_t);\n'+kt+'c->r[5]=rt_text(c->r[5]);',1)
    kt='void f_801372D4(Ctx*c){g_lastfn=0x801372D4u;'   # letter lookup of a font: widths of the accented letters
    if kt in s and 'rt_glyph' not in s:s=s.replace(kt,'void rt_glyph(uint32_t,uint32_t);\n'+kt+'rt_glyph(c->r[3],c->r[4]);',1)
    kt='void f_80152A7C(Ctx*c){g_lastfn=0x80152A7Cu;'   # unpack file (r3 name) to r4: accents are drawn into the font
    if kt in s and 'rt_unpacked' not in s:s=s.replace(kt,'void f_80152A7C_body(Ctx*c);void rt_unpacked(uint32_t,uint32_t);\n'
      +'void f_80152A7C(Ctx*c){uint32_t n_=c->r[3],d_=c->r[4];f_80152A7C_body(c);if(c->r[3])rt_unpacked(n_,d_);}\n'+kt.replace('f_80152A7C(','f_80152A7C_body('),1)
    kt='void f_801A211C(Ctx*c){g_lastfn=0x801A211Cu;'   # line of the plain system letters (r3 text, cursor in memory): options, pause, training
    if kt in s and 'rt_sys' not in s:s=s.replace(kt,'void f_801A211C_body(Ctx*c);void rt_sys(Ctx*c);\nvoid f_801A211C(Ctx*c){rt_sys(c);}\n'+kt.replace('f_801A211C(','f_801A211C_body(',1),1)
    k='void f_802D5714(Ctx*c){g_lastfn=0x802D5714u;'   # OSPanic(file,line,fmt,...): write it to the log
    if k in s and 'rt_panic_log' not in s:s=s.replace(k,k+'{extern void rt_panic_log(Ctx*);rt_panic_log(c);}',1)
    if s!=o:open(fn,'w').write(s);print('patched',os.path.basename(fn))
