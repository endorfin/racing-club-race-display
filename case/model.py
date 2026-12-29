"""Files for site/case: the 3D model (shapes used by both versions stored once), the test prints and one ZIP per version.
Run: uv run --no-project --python 3.12 --with build123d python model.py
"""
import base64, json, tempfile, zipfile
import numpy as np
from case import *
import case, snap
from snap import FOOT_PINS, PIN_T, pin

OUT = HERE + '/../site/case/model.json'
PRINT = HERE + '/../site/case/print/'

BASES = dict(shield='2a-base-18650-shield', lipo='2b-base-lipo')
README = """Renndisplay, Gehäuse: {title}

Noch nicht testgedruckt. Druck zuerst den Testrahmen aus dem Ordner 0-fit-test.

truss-tower-2x.stl brauchst du zweimal, alle anderen Teile einmal.
Lass die Teile so liegen, wie sie in der Datei sind. Keine Stützstruktur, 0,2 mm Schichthöhe.

{joints}

Anleitung: https://endorfin.github.io/racing-club-race-display/case/print/
"""
SCREWS = """Schrauben:
4x M3x6 für die Platine
4x M3x10 Senkkopf für den Rückdeckel an den Stützen
4x M3x8 Senkkopf für die Stützen auf der Plattform
4x M3x12 für den Rückdeckel
4x M3x12{head} für {last}"""
CLIPS = 'Du brauchst keine Schrauben. pins-10x.stl enthält 8 Clips und 2 als Reserve, am besten aus PETG.'


def stl(shape):
    with tempfile.NamedTemporaryFile(suffix='.stl') as f:
        export_stl(shape, f.name, tolerance=.02, angular_tolerance=.2)
        return open(f.name, 'rb').read()

def write_tests(printable):
    for name, joint, part in (('test-frame-screws', 'screws', 'frame'), ('test-frame-clips', 'clips', 'frame'), ('test-clip', 'clips', 'pin-and-block')):
        with open(PRINT + name + '.stl', 'wb') as f:
            f.write(stl(printable[joint]['0-fit-test/' + part]))

def write_packages(printable):
    for joint, bed in printable.items():
        files = {name: stl(shape) for name, shape in bed.items()}
        for battery, base in BASES.items():
            title = ('18650-Shield' if battery == 'shield' else 'LiPo') + (', geschraubt' if joint == 'screws' else ', gesteckt')
            screws = SCREWS.format(head='' if battery == 'shield' else ' Senkkopf', last='den Akkukasten' if battery == 'shield' else 'den Deckel der Plattform')
            text = README.format(title=title, joints=screws if joint == 'screws' else CLIPS)
            folder = f'race-display-case-{battery}-{joint}'
            content = {'LIESMICH.txt': text.encode()} | {n + '.stl': d for n, d in files.items() if n[:2] != '2a' and n[:2] != '2b' or n.startswith(base)}
            with zipfile.ZipFile(PRINT + folder + '.zip', 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
                for name, data in content.items():
                    info = zipfile.ZipInfo(f'{folder}/{name}', (2026, 1, 1, 0, 0, 0))
                    info.compress_type, info.external_attr = zipfile.ZIP_DEFLATED, 0o644 << 16
                    z.writestr(info, data)


def scene(SNAP):
    O = []
    name = (lambda part: getattr(snap, 'snap_' + part)) if SNAP else (lambda part: getattr(case, dict(tray='lipo_tray', lid='lipo_lid', base='shield_base', hull='shield_hull').get(part, part)))
    shell, cover, sign, tower, shield_base, shield_hull, lipo_tray, lipo_lid = map(name, ('shell', 'cover', 'sign', 'tower', 'base', 'hull', 'tray', 'lid'))
    def add(label,s,c,e=(0,0,0),k='both',at=None,g='b',tol=.05,**kw):
        v,f=s.tessellate(tol,.35); v=np.array([tuple(q) for q in v]); f=np.array(f)
        u,inv=np.unique(np.round(v*50).astype(int),axis=0,return_inverse=True); f=inv.reshape(-1)[f]
        f=f[(f[:,0]!=f[:,1])&(f[:,1]!=f[:,2])&(f[:,0]!=f[:,2])]; assert len(u)<65536
        O.append(dict(l=label,c=c,e=e,k=k,g=g,at=at or [[0,0,0]],v=base64.b64encode(u.astype('<i2').tobytes()).decode(),f=base64.b64encode(f.astype('<u2').tobytes()).decode(),**kw))
    def many(ss): return Compound(children=list(ss))
    # g='s': relative to the picture centre, 'b': relative to the table
    F,Bk,Up,Bd=(0,-85,30),(0,-22,30),(0,-85,52),(0,-52,30); S=dict(g='s')
    BL,MET,DK='#1f2024','#cfd2d6','#26272b'
    add('Bildschirm, Vorderteil',shell(),BL,F,**S); add('Schild',sign(),BL,Up,**S); add('Logo',sign_logo(),'#ffffff',Up,tol=.12,**S); add('Bildschirm, Rückdeckel',cover(),'#2c2d32',Bk,**S)
    add('Stütze',tower(),'#b4b8bf',(0,8,30),at=[[-TX,D,-CZ],[TX,D,-CZ]],**S)
    y0=FRONT+4.1; y1=y0+PCB_T; X,Z=PCB_X-PCB[0]/2,-PCB[1]/2
    pcb=box(X,-X+2*PCB_X,y0,y1,Z,-Z); H=[(PCB_X+a*HOLES[0]/2,c*HOLES[1]/2) for a in(-1,1) for c in(-1,1)]
    for q in H: pcb-=ycyl(*q,0,20,3.1)
    add('Display-Platine',pcb,'#e09a1b',Bd,**S)
    add('Lötringe',many([ycyl(*q,y1,y1+.06,5.6)-ycyl(*q,0,20,3.1) for q in H]),MET,Bd,**S)
    add('Glas',box(X+8,X+77.1,FRONT+.02,y0,-24.95,24.95),'#0a0a0c',Bd,**S)
    def comp(label,u0,u1,w0,w1,h,c): add(label,box(X+u0,X+u1,y1,y1+h,Z+w0,Z+w1),c,Bd,**S)
    comp('Micro-USB am Display',-1,5,9.5,17.5,2.7,MET); comp('USB-C am Display',-1.6,6.5,18.2,27.3,3.3,MET); comp('Stromanschluss, 4-polig',0,5,30.5,41.5,4.5,'#eee9dc')
    comp('SD-Karte',30,46,0,15,2,'#9a9da3'); comp('ESP32',60,86,16,34,3.1,'#6b6e75'); comp('Lautsprecher-Stecker',24,32,45,50,4.8,'#eee9dc'); comp('Taste BOOT',70.5,75,40,45,3,'#d8d2c2'); comp('Taste RESET',77.5,82,40,45,3,'#d8d2c2'); comp('Stecker CN1',52,61,.5,6,4.5,'#eee9dc'); comp('Stecker P3',67,76,.5,6,4.5,'#eee9dc')
    add('Chips',many([box(X+a,X+b,y1,y1+1.4,Z+c,Z+d) for a,b,c,d in((12,18,20,26),(24,29,22,27),(38,42,24,30),(48,53,30,34),(50,55,18,22))]),'#17181b',Bd,**S)
    def screw(d=3,l=8,head=5.6,cs=False): 
        s=Pos(0,0,-l/2)*Cylinder(d/2,l)+(Pos(0,0,-.8)*Cone(d/2,head/2,1.6) if cs else Pos(0,0,1.1)*Cylinder(head/2,2.2)); return s-Pos(0,0,(0 if cs else 2.2))*extrude(RegularPolygon(1.35,6),1.1,both=True)
    back=Rot(-90,0,0)
    if not SNAP:
        add('4× M3×6, Platine',many([Pos(x,y1,z)*back*screw(l=6) for x,z in H]),MET,(0,-36,30),**S)
        add('4× M3×12, Rückdeckel',many([Pos(x,D,z)*back*screw(l=12) for x,z in CORNERS]),MET,(0,24,30),**S)
        add('4× M3×10 Senkkopf, Rückdeckel an Stützen',many([Pos(s*TX,D-COVER,m-CZ)*Rot(90,0,0)*screw(l=10,cs=True) for s in(-1,1) for m in MOUNTS]),MET,(0,-36,30),**S)
    else:
        st=Pos(0,0,-PIN_T/2)*pin()
        add('4 Steckclips, Rückdeckel an Stützen',many([Pos(s*TX,D-1.3,m-CZ)*Rot(0,0,90)*st for s in(-1,1) for m in MOUNTS]),'#e8641b',(0,-42,30),**S)
    foot=lambda z:many([Pos(x,y,z)*Rot(180,0,0)*screw(l=8,cs=True) for x,y in FOOT_SCREWS])
    K='shield'; cy=(HY0+HY1)/2; q=(0,0,18); l=SHIELD_X0; zb=SB[4]+SHIELD_LIFT; zt=zb+1.6
    add('Plattform',shield_base(),'#a3a39e',k=K); add('Akkukasten',shield_hull(),'#f1f1ef',(0,34,62),k=K,hull=1)
    if SNAP: add('4 Steckclips, Stützen',many([Pos(x,y,5)*Rot(0,-90,0)*st for x,y in FOOT_PINS]),'#e8641b',(0,0,-24),k=K)
    else: add('4× M3×8 Senkkopf, Stützen',foot(5),MET,(0,0,-22),k=K); add('4× M3×12, Akkukasten',many([Pos(x,y,4)*Rot(180,0,0)*screw(l=12) for x,y in HULL_POSTS]),MET,(0,0,-22),k=K)
    b=box(l,l+99.2,cy-14.6,cy+14.6,zb,zt)
    for a in(1.9,97.3):
        for c in(-12.6,12.6): b-=zcyl(l+a,cy+c,0,30,3.2)
    def sh(label,s,c): add(label,s,c,q,k=K)
    sh('18650-Shield',b,'#15161a'); sh('Akku 18650',Pos(l+51,cy,zt+10.6)*Rot(0,90,0)*Cylinder(9.2,65),'#2f8f5b'); sh('Akku, Pluspol',Pos(l+17.8,cy,zt+10.6)*Rot(0,90,0)*Cylinder(4,1.6),MET)
    holder=box(l+14,l+90,cy-11,cy+11,zt,zt+19)-Pos(l+52,cy,zt+10.6)*Rot(0,90,0)*Cylinder(9.6,72.5)-box(l+24,l+80,cy-12,cy+12,zt+8,zt+20)-box(l+15.7,l+88.3,cy-9.4,cy+9.4,zt+10,zt+20)
    sh('Akkuhalter',holder,'#222327'); sh('Kontakte',many([box(l+15.8,l+16.6,cy-3.5,cy+3.5,zt+2,zt+17),box(l+87.4,l+88.2,cy-3.5,cy+3.5,zt+2,zt+17)]),'#d2ab45')
    ua=box(l-7.1,l+7,cy-7,cy+7,zt,zt+7)-box(l-8,l+4,cy-6.4,cy+6.4,zt+.6,zt+6.4)+box(l-6,l+4,cy-5.6,cy+5.6,zt+3.6,zt+5.6); sh('USB-A, Ausgang',ua,MET)
    sh('Schalter',box(l+7.7,l+16.3,cy+10.4,cy+14.4,zt,zt+3.6),'#101114'); sh('Schalterhebel',box(l+10,l+12,cy+14.4,cy+16.6,zt+.9,zt+2.7),'#f0f0f0')
    r_=l+99.2; mu=box(r_-13.3,r_-5.7,cy+9.4,cy+14.9,zb-2.8,zb)-box(r_-12.8,r_-6.2,cy+11,cy+16,zb-2.4,zb-.5); sh('Ladebuchse, Micro-USB',mu,MET)
    sh('Lade-LED L2',box(r_-38.3,r_-36.7,cy+3.5,cy+4.7,zb-.7,zb),'#ff2a2a'); O[-1]['glow']=1; sh('Lade-LED L1',box(r_-38.3,r_-36.7,cy+1.1,cy+2.3,zb-.7,zb),'#d9e6d2')
    sh('Spule',box(l+27,l+34,cy-10,cy-3,zb-3,zb),'#8b8e94'); sh('Bauteile am Shield',many([box(l+a,l+a+w,cy+c,cy+c+h,zb-1.6,zb) for a,w,c,h in((20,5,0,5),(66,5,0,5),(38,5,-8,3),(43,5,-8,3),(84,5,-13,3),(80,4,4,5),(17,3,8,3),(22,3,8,3),(27,3,8,3))]),'#2b2c31')
    K='lipo'; y=LB[2]+LW+.5; q=(0,0,14)
    add('Plattform, Wanne',lipo_tray(),'#a3a39e',k=K); add('Plattform, Deckel',lipo_lid(),'#a3a39e',(0,0,36),k=K,hull=1)
    if SNAP: add('4 Steckclips, Stützen',many([Pos(x,y,FLOOR+CAVITY)*Rot(0,-90,0)*st for x,y in FOOT_PINS]),'#e8641b',(0,0,24),k=K)
    else:
        add('4× M3×8 Senkkopf, Stützen',foot(FLOOR+CAVITY),MET,(0,0,26),k=K); add('4× M3×12 Senkkopf, Deckel',many([Pos(x,y_,0)*Rot(180,0,0)*screw(l=12,cs=True) for x,y_ in LID_POSTS]),MET,(0,0,-22),k=K)
    bt=box(-48.5,46,y,y+33.5,FLOOR,FLOOR+10.3); bt=fillet(bt.edges().filter_by(Axis.X),2.5); add('LiPo 103395',bt,'#dfe2e7',q,k=K); add('LiPo, Anschlussseite',box(46,48.5,y+1,y+32.5,FLOOR+1,FLOOR+9),'#d79a2b',q,k=K)
    add('Lademodul (Platzhalter)',box(16,61,26,49,FLOOR+1.6,FLOOR+3.2),'#1f4fa3',q,k=K); add('Ladebuchse',box(54,61.5,34.5,43.5,FLOOR+3.2,FLOOR+6.4),MET,q,k=K); add('Spule',box(34,41,30,37,FLOOR+3.2,FLOOR+6.6),'#33353a',q,k=K)
    add('Schalter',box(-30-6.5,-30+6.5,LB[3]-12,LB[3]-.2,FLOOR+2.3,FLOOR+10.5)+box(-30-7.5,-30+7.5,LB[3],LB[3]+1.5,FLOOR+1.6,FLOOR+11.2),'#141518',(0,16,0),k=K)
    return O, dict(cz=CZ, cable=[-TX+CABLE[0], D+CABLE[1]], cy=(HY0+HY1)/2, plug=[l-7.1, (HY0+HY1)/2, zt+3.5], usb=[X-1.6, y1+1.7, Z+22.75], jst=[X, y1+2.2, Z+36])


if __name__ == '__main__':
    (screwed, points), (snapped, _) = scene(False), scene(True)
    both = [p for p in screwed if p in snapped]
    parts = both + [dict(p, j='screw') for p in screwed if p not in both] + [dict(p, j='snap') for p in snapped if p not in both]
    with open(OUT, 'w') as f:
        json.dump(dict(points, parts=parts), f, separators=(',', ':'), ensure_ascii=False)
    printable = dict(screws=build()[1], clips=snap.snap_build()[1])
    write_tests(printable)
    write_packages(printable)
    print(len(both), 'shared,', len(parts), 'parts,', os.path.getsize(OUT) // 1024, 'KB')
