"""Usage: rotulos.py <work folder with lbl.pk made by rot_extrae.py>. Writes runtime/rotulos.h: which drawn signs to redraw, their text per language, and the measures/colours of each (numbers only)"""
import sys,re,pickle,numpy as np
from PIL import Image
S=sys.argv[1]+'/';T=pickle.load(open(S+'lbl.pk','rb'))
def dec(t):
    W,H,f,r=t['W'],t['H'],t['f'],np.frombuffer(t['raw'],np.uint8)
    if f==14:
        bw,bh=(W+7)//8,(H+7)//8;b=r[:bw*bh*32].reshape(bh,bw,2,2,8);b=b.transpose(0,2,1,3,4).reshape(bh*2,bw*2,8).astype(np.int32)
        c0=b[...,0]<<8|b[...,1];c1=b[...,2]<<8|b[...,3]
        e=lambda c:np.stack([(c>>11)*255//31,(c>>5&63)*255//63,(c&31)*255//31,c*0+255],-1)
        a,d=e(c0),e(c1);op=(c0>c1)[...,None];z=np.zeros_like(a)
        p=np.stack([a,d,np.where(op,(5*a+3*d)//8,(a+d)//2),np.where(op,(3*a+5*d)//8,z)],-2)
        o=np.zeros((bh*8,bw*8,4),np.uint8)
        for y in range(4):
            for x in range(4):
                i=b[...,4+y]>>(6-2*x)&3;o[y::4,x::4]=np.take_along_axis(p,i[...,None,None],-2)[...,0,:]
        return Image.fromarray(o[:H,:W],'RGBA')
    if f==6:
        bw,bh=(W+3)//4,(H+3)//4;b=r[:bw*bh*64].reshape(bh,bw,64);g=lambda k,s:b[...,k*32+s:k*32+32:2].reshape(bh,bw,4,4).transpose(0,2,1,3).reshape(bh*4,bw*4)[:H,:W]
        return Image.fromarray(np.stack([g(0,1),g(1,0),g(1,1),g(0,0)],-1).astype(np.uint8),'RGBA')
    BP={0:(8,8,4),1:(8,4,8),2:(8,4,8),3:(4,4,16),8:(8,8,4),9:(8,4,8),5:(4,4,16),4:(4,4,16)}
    if f not in BP:return None
    a,b,bp=BP[f];bw,bh=(W+a-1)//a,(H+b-1)//b
    if bp==4:v=np.stack([r>>4,r&15],-1).reshape(-1).astype(np.int32)
    elif bp==8:v=r.astype(np.int32)
    else:v=r[::2].astype(np.int32)<<8|r[1::2]
    v=v[:bw*bh*a*b].reshape(bh,bw,b,a).transpose(0,2,1,3).reshape(bh*b,bw*a)[:H,:W]
    if f in(8,9):
        if not t.get('pal'):return None
        pf,pb=t['pal'];c=np.frombuffer(pb,'>u2').astype(np.int32)
        if pf==2:h=c>>15;P=[np.where(h,(c>>s&31)*8,(c>>k&15)*17) for s,k in((10,8),(5,4),(0,0))]+[np.where(h,255,(c>>12&7)*36)]
        elif pf==1:P=[(c>>11)*8,(c>>5&63)*4,(c&31)*8,c*0+255]
        else:P=[c&255]*3+[c>>8]
        P=np.stack(P,-1);v=np.minimum(v,len(P)-1);return Image.fromarray(P[v].astype(np.uint8),'RGBA')
    if f==0:L=v*17;q=(L,L,L,L)
    if f==1:q=(v,v,v,v)
    if f==2:L=(v&15)*17;q=(L,L,L,(v>>4)*17)
    if f==3:L=v&255;q=(L,L,L,v>>8)
    if f==4:q=((v>>11)*8,(v>>5&63)*4,(v&31)*8,v*0+255)
    if f==5:h=v>>15;q=tuple(np.where(h,(v>>s&31)*8,(v>>k&15)*17) for s,k in((10,8),(5,4),(0,0)))+(np.where(h,255,(v>>12&7)*36),)
    return Image.fromarray(np.stack(q,-1).astype(np.uint8),'RGBA')
# en | es fr it de ca gl
TX='''
ARC|ARCADE|ARCADE|ARCADE|ARCADE|ARCADE|ARCADE|ARCADE
VS|VERSUS|VERSUS|VERSUS|VERSUS|VERSUS|VERSUS|VERSUS
TRA|TRAINING|ENTRENAMIENTO|ENTRAÎNEMENT|ALLENAMENTO|TRAINING|ENTRENAMENT|ADESTRAMENTO
SUR|SURVIVAL|SUPERVIVENCIA|SURVIE|SOPRAVVIVENZA|SURVIVAL|SUPERVIVÈNCIA|SUPERVIVENCIA
TIM|TIME ATTACK|CONTRARRELOJ|CONTRE LA MONTRE|SFIDA A TEMPO|ZEITANGRIFF|CONTRARELLOTGE|CONTRARRELOXO
SHO|SHOP|TIENDA|BOUTIQUE|NEGOZIO|SHOP|BOTIGA|TENDA
GAL|GALLERY|GALERÍA|GALERIE|GALLERIA|GALERIE|GALERIA|GALERÍA
OPT|OPTIONS|OPCIONES|OPTIONS|OPZIONI|OPTIONEN|OPCIONS|OPCIÓNS
PLA|PLAY DATA|ESTADÍSTICAS|STATISTIQUES|STATISTICHE|SPIELDATEN|ESTADÍSTIQUES|ESTATÍSTICAS
EXT|EXTRA GAME|JUEGO EXTRA|JEU BONUS|GIOCO EXTRA|EXTRASPIEL|JOC EXTRA|XOGO EXTRA
CHA|CHARACTERS|PERSONAJES|PERSONNAGES|PERSONAGGI|CHARAKTERE|PERSONATGES|PERSONAXES
MOV|MOVIES|VÍDEOS|VIDÉOS|FILMATI|VIDEOS|VÍDEOS|VÍDEOS
OPM|OPENING MOVIE|VÍDEO DE APERTURA|VIDÉO D'INTRO|FILMATO D'APERTURA|INTRO-VIDEO|VÍDEO D'OBERTURA|VÍDEO DE APERTURA
OP2|OPENING MOVIE-2|VÍDEO DE APERTURA 2|VIDÉO D'INTRO 2|FILMATO D'APERTURA 2|INTRO-VIDEO 2|VÍDEO D'OBERTURA 2|VÍDEO DE APERTURA 2
EXM|EXTRA MOVIE|VÍDEO EXTRA|VIDÉO BONUS|FILMATO EXTRA|EXTRAVIDEO|VÍDEO EXTRA|VÍDEO EXTRA
ILL|ILLUSTRATIONS|ILUSTRACIONES|ILLUSTRATIONS|ILLUSTRAZIONI|ILLUSTRATIONEN|IL·LUSTRACIONS|ILUSTRACIÓNS
SIL|SPECIAL ILLUSTRATIONS|ILUSTRACIONES ESPECIALES|ILLUSTRATIONS SPÉCIALES|ILLUSTRAZIONI SPECIALI|SPEZIALILLUSTRATIONEN|IL·LUSTRACIONS ESPECIALS|ILUSTRACIÓNS ESPECIAIS
STS|STAGES|ESCENARIOS|STAGES|STAGE|STAGES|ESCENARIS|ESCENARIOS
BGM|BGM|MÚSICA|MUSIQUE|MUSICA|MUSIK|MÚSICA|MÚSICA
V3D|VIEW 3D MODEL|VER MODELO 3D|VOIR MODÈLE 3D|MODELLO 3D|3D-MODELL ANSEHEN|VEURE MODEL 3D|VER MODELO 3D
MAI|MAIN MENU|MENÚ PRINCIPAL|MENU PRINCIPAL|MENU PRINCIPALE|HAUPTMENÜ|MENÚ PRINCIPAL|MENÚ PRINCIPAL
CON|CONTINUE?|¿CONTINUAR?|CONTINUER ?|CONTINUARE?|WEITER?|CONTINUAR?|CONTINUAR?
GOV|GAME OVER|FIN DEL JUEGO|FIN DE PARTIE|FINE PARTITA|GAME OVER|FI DEL JOC|FIN DO XOGO
OK|OK|OK|OK|OK|OK|D'ACORD|OK
BAC|Back|Volver|Retour|Indietro|Zurück|Tornar|Volver
SEL|Select|Elegir|Choisir|Scegli|Wählen|Triar|Escoller
NXT|NEXTSTAGE|SIGUIENTE FASE|STAGE SUIVANT|STAGE SUCCESSIVO|NÄCHSTE STAGE|FASE SEGÜENT|SEGUINTE FASE
STG|STAGE|FASE|STAGE|STAGE|STAGE|FASE|FASE
FST|FINAL STAGE|FASE FINAL|STAGE FINAL|STAGE FINALE|FINALE|FASE FINAL|FASE FINAL
TIE|TIME|TIEMPO|TEMPS|TEMPO|ZEIT|TEMPS|TEMPO
VIT|VITAL|VIDA|VIE|VITA|LEBEN|VIDA|VIDA
TOT|TOTAL|TOTAL|TOTAL|TOTALE|GESAMT|TOTAL|TOTAL
PER|PERFECT|PERFECTO|PARFAIT|PERFETTO|PERFEKT|PERFECTE|PERFECTO
S1|SELECT YOUR~1st~CHARACTER|ELIGE TU~PRIMER~PERSONAJE|CHOISISSEZ~LE PREMIER~PERSONNAGE|SCEGLI IL~PRIMO~PERSONAGGIO|WÄHLE DEINEN~ERSTEN~CHARAKTER|TRIA EL TEU~PRIMER~PERSONATGE|ESCOLLE~O PRIMEIRO~PERSONAXE
S2|SELECT YOUR~2nd~CHARACTER|ELIGE TU~SEGUNDO~PERSONAJE|CHOISISSEZ~LE SECOND~PERSONNAGE|SCEGLI IL~SECONDO~PERSONAGGIO|WÄHLE DEINEN~ZWEITEN~CHARAKTER|TRIA EL TEU~SEGON~PERSONATGE|ESCOLLE~O SEGUNDO~PERSONAXE
CSE|CHARACTER SELECT|ELIGE PERSONAJE|PERSONNAGES|PERSONAGGI|CHARAKTERWAHL|TRIA PERSONATGE|ESCOLLE PERSONAXE
SSE|STAGE SELECT|ELIGE ESCENARIO|CHOIX DU STAGE|SCEGLI STAGE|STAGEWAHL|TRIA ESCENARI|ESCOLLE ESCENARIO
WIN|YOU WIN|HAS GANADO|VICTOIRE|HAI VINTO|GEWONNEN|HAS GUANYAT|GAÑACHES
LOS|YOU LOSE|HAS PERDIDO|DÉFAITE|HAI PERSO|VERLOREN|HAS PERDUT|PERDICHES
W1|1P WIN|GANA J1|J1 GAGNE|VINCE G1|SP1 SIEGT|GUANYA J1|GAÑA X1
W2|2P WIN|GANA J2|J2 GAGNE|VINCE G2|SP2 SIEGT|GUANYA J2|GAÑA X2
DRA|DRAW|EMPATE|ÉGALITÉ|PAREGGIO|REMIS|EMPAT|EMPATE
TOV|TIME OVER|TIEMPO|TEMPS ÉCOULÉ|TEMPO SCADUTO|ZEIT UM|TEMPS ESGOTAT|TEMPO ESGOTADO
NHE|NEW HERO|NUEVO HÉROE|NOUVEAU HÉROS|NUOVO EROE|NEUER HELD|NOU HEROI|NOVO HEROE
HCO|HERE COMES|AQUÍ LLEGA|VOICI|ECCO|DA KOMMT|JA ARRIBA|AQUÍ CHEGA
ANH|A NEW HERO|UN NUEVO HÉROE|UN NOUVEAU HÉROS|UN NUOVO EROE|EIN NEUER HELD|UN NOU HEROI|UN NOVO HEROE
WAR|WARNING!|¡PELIGRO!|DANGER !|ATTENZIONE!|WARNUNG!|PERILL!|PERIGO!
PTI|PLAY TIME|TIEMPO DE JUEGO|TEMPS DE JEU|TEMPO DI GIOCO|SPIELZEIT|TEMPS DE JOC|TEMPO DE XOGO
CRA|COMPLETE~RATE|PROGRESO|PROGRESSION|PROGRESSI|FORTSCHRITT|PROGRÉS|PROGRESO
NCL|NUMB OF~CLEARS|VECES~SUPERADO|PARTIES~TERMINÉES|PARTITE~FINITE|ABSCHLÜSSE|COPS~SUPERAT|VECES~SUPERADO
CZE|CURRENT~ZENNY|ZENNY~ACTUAL|ZENNY~ACTUELS|ZENNY~ATTUALI|ZENNY~AKTUELL|ZENNY~ACTUAL|ZENNY~ACTUAL
TZE|TOTAL ZENNY~EARNED|ZENNY TOTAL~GANADO|TOTAL ZENNY~GAGNÉS|ZENNY TOTALI~OTTENUTI|ZENNY GESAMT~VERDIENT|ZENNY TOTAL~GUANYAT|ZENNY TOTAL~GAÑADO
R1|SCORE RANKINGS|MEJORES PUNTUACIONES|MEILLEURS SCORES|MIGLIORI PUNTEGGI|PUNKTE-RANGLISTE|MILLORS PUNTUACIONS|MELLORES PUNTUACIÓNS
R2|WINNER RANKINGS|MÁS VICTORIAS|MEILLEURS VAINQUEURS|PIÙ VITTORIE|SIEGER-RANGLISTE|MÉS VICTÒRIES|MÁIS VITORIAS
R3|TIME ATTACK RANKINGS|RÉCORDS CONTRARRELOJ|RECORDS CONTRE LA MONTRE|RECORD SFIDA A TEMPO|ZEITANGRIFF-RANGLISTE|RÈCORDS CONTRARELLOTGE|RÉCORDS CONTRARRELOXO
R4|SURVIVAL RANKINGS|RÉCORDS DE SUPERVIVENCIA|RECORDS DE SURVIE|RECORD SOPRAVVIVENZA|SURVIVAL-RANGLISTE|RÈCORDS DE SUPERVIVÈNCIA|RÉCORDS DE SUPERVIVENCIA
R5|CHARACTER RANKINGS|PERSONAJES MÁS USADOS|PERSONNAGES FAVORIS|PERSONAGGI PIÙ USATI|CHARAKTER-RANGLISTE|PERSONATGES MÉS USATS|PERSONAXES MÁIS USADOS
SP1|SPECIAL1|ESPECIAL 1|SPÉCIAL 1|SPECIALE 1|SPEZIAL 1|ESPECIAL 1|ESPECIAL 1
SP2|SPECIAL2|ESPECIAL 2|SPÉCIAL 2|SPECIALE 2|SPEZIAL 2|ESPECIAL 2|ESPECIAL 2
SP3|SPECIAL3|ESPECIAL 3|SPÉCIAL 3|SPECIALE 3|SPEZIAL 3|ESPECIAL 3|ESPECIAL 3
SP4|SPECIAL4|ESPECIAL 4|SPÉCIAL 4|SPECIALE 4|SPEZIAL 4|ESPECIAL 4|ESPECIAL 4
SP5|SPECIAL5|ESPECIAL 5|SPÉCIAL 5|SPECIALE 5|SPEZIAL 5|ESPECIAL 5|ESPECIAL 5
G1|Wasteland|Páramo|Désert|Landa desolata|Ödland|Erm|Ermo
G2|Yatterman's Workshop|Taller de~Yatterman|Atelier de~Yatterman|Officina di~Yatterman|Yattermans~Werkstatt|Taller de~Yatterman|Taller de~Yatterman
G4|Galactor Base|Base de Galactor|Base de Galactor|Base di Galactor|Galactor-Basis|Base de Galactor|Base de Galactor
G5|Burning Wasteland|Páramo~en llamas|Désert~en flammes|Landa~in fiamme|Brennendes~Ödland|Erm~en flames|Ermo~en chamas
G7|Daigo Temple~(Cherry Blossoms)|Templo Daigo~(cerezos)|Temple Daigo~(cerisiers)|Tempio Daigo~(ciliegi)|Daigo-Tempel~(Kirschblüte)|Temple Daigo~(cirerers)|Templo Daigo~(cerdeiras)
G8|Gesellschaft~(Clear Skies)|Gesellschaft~(despejado)|Gesellschaft~(ciel clair)|Gesellschaft~(sereno)|Gesellschaft~(klar)|Gesellschaft~(serè)|Gesellschaft~(despexado)
G9|Aensland Castle|Castillo~de Aensland|Château~d'Aensland|Castello~di Aensland|Schloss~Aensland|Castell~d'Aensland|Castelo~de Aensland
G10|Uncharted Region of China|Tierras vírgenes~de China|Contrée inexplorée~de Chine|Terre inesplorate~della Cina|Unerforschtes~China|Terres verges~de la Xina|Terras virxes~da China
G11|Daigo Temple~(Moonlight)|Templo Daigo~(luz de luna)|Temple Daigo~(clair de lune)|Tempio Daigo~(chiaro di luna)|Daigo-Tempel~(Mondlicht)|Temple Daigo~(clar de lluna)|Templo Daigo~(luar)
G12|Gesellschaft~(Storm)|Gesellschaft~(tormenta)|Gesellschaft~(tempête)|Gesellschaft~(tempesta)|Gesellschaft~(Sturm)|Gesellschaft~(tempesta)|Gesellschaft~(treboada)
G13|Orbital Ring Systems~Cargo Bay|Bodega del~Anillo Orbital|Soute de~l'Anneau orbital|Stiva dell'Anello~Orbitale|Frachtraum des~Orbitalrings|Bodega de l'Anell~Orbital|Adega do~Anel Orbital
G14|Willamette Parkview Mall|Centro comercial~Willamette|Centre commercial~Willamette|Centro commerciale~Willamette|Willamette-~Einkaufszentrum|Centre comercial~Willamette|Centro comercial~Willamette
G15|Ark of Yamato|Arca de Yamato|Arche de Yamato|Arca di Yamato|Arche von Yamato|Arca de Yamato|Arca de Yamato
H4|Zoom in~Zoom out~Slide~Back|Ampliar~Reducir~Mover~Volver|Agrandir~Réduire~Déplacer~Retour|Ingrandisci~Riduci~Sposta~Indietro|Vergrößern~Verkleinern~Bewegen~Zurück|Ampliar~Reduir~Moure~Tornar|Ampliar~Reducir~Mover~Volver
H3|Rotate~Zoom~Back|Girar~Zoom~Volver|Tourner~Zoom~Retour|Ruota~Zoom~Indietro|Drehen~Zoom~Zurück|Girar~Zoom~Tornar|Xirar~Zoom~Volver
H2|Slide~Back|Mover~Volver|Déplacer~Retour|Sposta~Indietro|Bewegen~Zurück|Moure~Tornar|Mover~Volver
G16|Training Stage|Entrenamiento|Entraînement|Allenamento|Training|Entrenament|Adestramento
PWI|WINS|VICTORIAS|VICTOIRES|VITTORIE|SIEGE|VICTÒRIES|VITORIAS
PSC|SCORE|PUNTOS|SCORE|PUNTI|PUNKTE|PUNTS|PUNTOS
PCO|PASS|CLAVE|CODE|CODICE|CODE|CLAU|CLAVE
'''
# key: name[:ordinal]=text;  * shear  # glow  2 repeated twice
MP='''arcade00=ARC vs00=VS training00=TRA survival00=SUR timeattack00=TIM shop00=SHO gallery00=GAL option00=OPT playdata00=PLA minigame00=EXT character00=CHA
character01.tpl=CHA* chracter.tpl=CHA* movie.tpl=MOV* movie01.tpl=MOV* movie00:0=MOV movie00:1=OPM* movie01:1=OP2* movie02=EXM* shop_mov_op=OPM* gallery.tpl@310=GAL* illust.tpl=ILL* illust00=SIL specialillust.tpl=SIL*
stage.tpl=STS* stage00=STS stage01.tpl=STS* sound00=BGM 3dmodel.tpl=V3D* mainmenu00=MAI mainmenu01=MAI# mainmenu00(1).tpl=MAI* mainmenu00.tpl=SHO* title.tpl=MAI* continue=CON* gameover=GOV
kettei.tpl:0=OK modoru.tpl:0=BAC sentaku.tpl=SEL nextstg=NXT stage=STG stage0=STG# stage2=STG STAGE.tpl=STG STAGE_FINAL.tpl=FST time=TIE vital=VIT total=TOT perfect=PER 1stmoji=S1 2ndmoji=S2
characterselect00=CSE2 characterselect01=CSE2 stageselect00=SSE2 stageselect01=SSE2 stageselect00b=SSE2 stageselect01b=SSE2
5_youwin.tpl=WIN 5_youlose.tpl=LOS 5_1pwin.tpl=W1 5_2pwin.tpl=W2 4_draw.tpl=DRA 4_time_up.tpl=TOV 4_perfect.tpl=PER NEW_HERO.tpl=NHE herecomest.tpl=HCO newhero.tpl=ANH warning.tpl=WAR survival.tpl=SUR timeattack.tpl=TIM training.tpl=TRA
play_data00.tpl=PTI play_data01.tpl=CRA play_data02.tpl=NCL play_data03.tpl=CZE play_data04.tpl=TZE play_title1.tpl=R1 play_title2.tpl=R2 play_title3.tpl=R3 play_title4.tpl=R4 play_title5.tpl=R5 play_title6.tpl=PLA
pass_wins=PWI pass_score=PSC pass_pass=PCO pass_stage=STG pass_time=TIE
shop_p01=SP1* shop_p02=SP2* shop_p03=SP3* shop_p04=SP4* shop_p05=SP5* '''+' '.join('shop_stgname_%02d=G%d*'%(i,i) for i in(1,2,4,5,7,8,9,10,11,12,13,14,15,16))+' stgname09.tpl:0=G9*'
txt=[l.split('|') for l in TX.strip().split('\n')];K={l[0]:i for i,l in enumerate(txt)}
for l in txt: assert len(l)==8,l
def dist(m):   # chamfer-free: iterated erosion, enough for a few pixels
    d=np.zeros(m.shape,int);c=np.pad(m,1);k=0
    while c.any() and k<40:
        k+=1;d[c[1:-1,1:-1]]=k;p=np.pad(c[1:-1,1:-1],1)
        e=p[1:-1,1:-1]&p[:-2,1:-1]&p[2:,1:-1]&p[1:-1,:-2]&p[1:-1,2:]
        if k%2==0:e&=p[:-2,:-2]&p[2:,2:]&p[:-2,2:]&p[2:,:-2]
        c=np.pad(e,1)
    return d
out=[];N={}
for h,t in T.items():
    for n in t['n']:N.setdefault(n,[]).append((h,t))
names=sorted
for tok in MP.split():
    k,v=re.fullmatch(r'(.+?)=(.+)',tok).groups();fl=''
    while v not in K:fl+=v[-1];v=v[:-1]
    w=None;o=None
    if '@' in k:k,w=k.split('@')
    if ':' in k:k,o=k.split(':')
    L=[x for x in N.get(k,[]) if not w or x[1]['W']==int(w)]
    # same order as the contact sheet
    if o is not None:L=L[int(o):int(o)+1]
    if not L:print('??',tok);continue
    for h,t in L:
        im=np.asarray(dec(t)).astype(int);A=im[...,3];glow='#' in fl
        m=A>(24 if glow else 128)
        if not m.any():print('vacio',tok);continue
        ys=np.where(m.any(1))[0];xs=np.where(m.any(0))[0];x0,x1,y0,y1=xs[0],xs[-1]+1,ys[0],ys[-1]+1
        if '2' in fl:x1=x0+(t['W']//2-2*x0%8)-4 if x1>t['W']//2 else x1
        d=dist(m);mx=np.percentile(d[m],97);core=d>=max(1,mx*.8);fill=im[core][:,:3].mean(0)
        prof=[im[(d==q)&m].mean(0) for q in range(1,int(mx)+1) if ((d==q)&m).any()]
        k2=0
        for q,c in enumerate(prof):
            if np.abs(c[:3]-fill).sum()>150:k2=q+1
        k2=min(k2,12);k2=k2 if k2<len(prof) else max(0,len(prof)-2)
        bands=[]
        for q in range(k2):
            c=prof[q]
            if bands and np.abs(c[:3]-bands[-1][1][:3]).sum()<90:bands[-1][0]+=1;bands[-1][1]=c if bands[-1][0]<3 else (bands[-1][1]+c)/2
            else:bands.append([1,c])
        # an antialiased one pixel step between two bands is not a band
        bb=[]
        for q,b in enumerate(bands):
            if b[0]==1 and len(bands)>1 and bb: bb[-1][0]+=1
            elif b[0]==1 and len(bands)>1 and not bb: bands[q+1][0]+=1 if q+1<len(bands) else 0
            else:bb.append(b)
        bands=bb[:3]
        if glow:bands=[[1,np.array([255,255,255,p[3]])] for p in prof[:12]];fill=np.array([255.]*3)
        g=[]
        deep=(d>k2+1)&m if ((d>k2+1)&m).any() else core
        for q in range(5):
            a=y0+(y1-y0)*q//5;b=y0+(y1-y0)*(q+1)//5;s=im[a:b][deep[a:b]]
            g.append(np.median(s[:,:3],0) if len(s)>8 else None)
        gx=[]
        for q in range(5):
            a=x0+(x1-x0)*q//5;b=x0+(x1-x0)*(q+1)//5;s=im[:,a:b][deep[:,a:b]];gx.append(np.median(s[:,:3],0) if len(s)>8 else None)
        sp=lambda G:max([np.abs(p-q).sum() for p in G if p is not None for q in G if q is not None]+[0])
        hz=sp(gx)>sp(g)+60
        if hz:g=gx
        g=[x if x is not None else next((y for y in g[i:]+g[::-1] if y is not None),fill) for i,x in enumerate(g)]
        if re.match(r'shop_(stg|mov|p0)|minigame|movie0',k):bands=[[3 if t['W']==256 else 4,np.zeros(3)]];g=[np.array([255.]*3)]*5;hz=False
        if k in('survival.tpl','timeattack.tpl','training.tpl'):bands=[[2,np.array([16.,24,40])]];g=[np.array(c,float) for c in((200,236,244),(176,220,236),(140,196,216),(120,176,200),(104,160,184))];hz=False
        X=lambda c,a=255:'0x%08X'%(int(a)<<24|int(c[0])<<16|int(c[1])<<8|int(c[2]))
        f=(1 if '*' in fl else 0)|(2 if glow else 0)|(4 if '2' in fl else 0)|(8 if hz else 0)|(16 if k.startswith('play_data') else 0)
        out.append((h,'{0x%016xull,%d,%d,%d,%d,%d,%d,%d,%d,%d,{%s},{%s},{%s}},/* %s */'%(h,t['W'],t['H'],x0,y0,x1,y1,K[v],f,len(bands),','.join(str(b[0]) for b in bands)or'0',','.join(X(b[1],b[1][3] if glow else 255) for b in bands)or'0',','.join(X(c) for c in g),k)))
# gallery, help of the buttons: only the words are redrawn, the icons come from the texture itself (English pictures: pack 1000)
for h,n,H in((0xa6183eb19ea69e13,2,42),(0x16c023841b80c666,4,80),(0x8caeda07a7888a94,3,64),(0x265a5d4fb1b2e2fd,2,42),(0x82d6754e8dcdf3ad,4,80),(0xae211b66a0fd10e2,3,64),
 (0x64cf982ce5031f09,2,42),(0x3f620b5107e5056c,4,80),(0x328b41c598817629,3,64),(0xe0b802cb0e29f6b4,4,80),(0x9cb0a4f9cc4ae886,3,64)):
    c=14 if n==3 else 11.5
    out.append((h,'{0x%016xull,128,%d,7,%d,92,%d,%d,32,1,{1},{0xFF000000},{0xFFFFFFFF,0xFFFFFFFF,0xFFFFFFFF,0xFFFFFFFF,0xFFFFFFFF}},/* gallery help */'%(h,H,round(c-6.5),round(c+6.5+18.9*(n-1)),K['H%d'%n])))
out.sort()
s='''/* Drawn signs of the game (textures) that are redrawn in the language of the F1 menu. Made by tools/trad/rotulos.py.
   Only measures, colours and texts: no picture of the game is stored. ~ = new line. Columns: en es fr it de ca gl */
static const wchar_t*const ROT_T[][7]={
'''+'\n'.join('{'+','.join('L"%s"'%x for x in l[1:])+'},/* %s */'%l[0] for l in txt)+'''
};
typedef struct{unsigned long long h;short W,H,x0,y0,x1,y1;unsigned char t,fl,nb;unsigned char bw[12];unsigned bc[12],fill[5];}Rot; /* fl: 1 slanted 2 glow 4 twice in a row 8 colours run sideways 16 lines to the left 32 words of a list, icons kept */
static const Rot ROT[]={
'''+'\n'.join(o[1] for o in out)+'\n};\n'
open('runtime/rotulos.h','w',encoding='utf-8',newline='\n').write(s);print(len(out),'rotulos',len(txt),'textos')
