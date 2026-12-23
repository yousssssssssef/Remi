from verify_fab import *
import pathlib, math, re, zipfile
from shapely import affinity
from shapely.geometry import box
from shapely.ops import unary_union
from collections import defaultdict
HERE=here
s=(here/'build_board.py').read_text()
scope={'__file__':str(here/'build_board.py')}
exec(s[:s.index('include("legend.py")')]+s[s.index('def polys('):s.index('allcu = unary_union')],scope)
out=here/'cnc'
gbr=out/'gerbers';gbr.mkdir(parents=True,exist_ok=True)
scope['OUT']=gbr
def flip(g): return affinity.scale(g,-1,1,origin=(26.5,0))
tracks=flip(unary_union([scope['seed'],scope['others'],scope['drills']]))
# All design operations in cutter view. Gerbers saved in normal front coordinates.
marks=[]
def label(s,x,y,h=1.18,angle=0):
    a=scope['text'](s,x,y,h,'c',False)
    if angle:a=affinity.rotate(a,angle,(x,y))
    marks.append((s,a))
def logo(name,w,x,y):return scope['art'](name+'.png',w,x,y).buffer(.03)
logos=[logo('wordmark',15,33,10),logo('mascot',12,40,76)]
label('REV 4.2C',33,5.6,1.5)
label('ESP32-S3',40,67.45,1.5)
label('USB',40,85,1.25)
label('GND   5V',13.55,83.3)
label('IN −',7.55,75)
label('IN +',7.55,71.5)
label('SW2',7.55,68)
label('BOOST',6,83.3,1.25)
label('AMP',9,52.7,1.2)
for y,n in zip([50.4,47.86,45.32,42.78,40.24,37.92,36.33],['LRC','BCLK','DIN','GAIN','SD','GND','VIN']):label(n,7.5 if n=='VIN' else 9,y,.88 if n=='VIN' else 1.05)
for x,n in zip([12.35,14.35,16.35,18.35,20.35,22.35],['SD','WS','SCK','L/R','GND','3V3']):label(n,x-.76,24.61,.82,90)
for x,n in zip([30.4,39.06,40.94,42.8,44.6,46.4],['5V','15','GND','14','2','U0R']):label(n,x,22.85,1.05,90)
label('CAM',34.6,22.8)
label('LIGHT   L1   L2   L−   13',40,18.5)
label('PWR   SW1   B+   B−   GND',33,15.85)
label('TEST',41,58)
label('TFT GND LED VCC SCK',42.95,64.43,.85)
label('SDA  A0  RST  CS',42.95,61.85,.91)
for y,n in [(63,'3V3'),(59,'5V'),(55,'GND')]:label(n,35.55,y,1.1)
label('R3  R2  100',42.3,51.7,1.04)
label('Q1    R1  1k',42.3,54,1.04)
for n,a in marks+list(zip(['word','mascot'],logos)):
    if a.distance(tracks)<.65 or a.distance(flip(board).boundary)<.7: print(n,tuple(round(v,2) for v in a.bounds),round(a.distance(tracks),3),round(a.distance(flip(board).boundary),3))
label('ENC   CLK   DT   SW   +   GND',32.5,2.5,1.05)
label('CHG   OUT+   B+   B−   OUT−',33,13.56,1.0)
view=flip(board)
artwork=[a for n,a in marks]+logos
for i,a in enumerate(artwork):
    if a.distance(tracks)<.55 or a.distance(view.boundary)<.6:print('WARN',i,a.bounds,a.distance(tracks),a.distance(view.boundary))
    for j,b in enumerate(artwork[:i]):
        if a.distance(b)<.4:print('near',i,j,a.distance(b))
pockets=unary_union([a.envelope.buffer(.46) for a in artwork]).buffer(.34).buffer(-.34)
print('pocket to tracks',pockets.distance(tracks))
raw=flip(cu).difference(pockets)
base=unary_union([g for g in raw.geoms if g.intersects(tracks)])
def audit(mat):
    cut=flip(mat).difference(unary_union([Point(x,y).buffer(d/2,quad_segs=32) for x,y,d in actual]))
    connected(cut.geoms)
    plane=next(p for p in cut.geoms if p.distance(Point(20.8,55))<.001)
    core=plane.buffer(-.20)
    main=max(getattr(core,'geoms',[core]),key=lambda g:g.area)
    for n,net,x,y,w,h,d in data['pads']:
        if net=='GND':check(main.distance(Point(x,y))<=d/2+.215,'Narrow ground '+n)
assert pockets.disjoint(tracks);audit(base)
from shapely.geometry import MultiLineString
from shapely.ops import substring
from shapely import get_parts
from math import dist
def rings(g,step):
    loops=[]
    while not g.is_empty:
        for p in get_parts(g):
            for r in [p.exterior,*p.interiors]:
                if r.length>.012: loops.append(list(r.simplify(.0015).coords))
        g=g.buffer(-step,quad_segs=8)
    return loops
def swept(paths,r):
    return unary_union([LineString(p).buffer(r,quad_segs=12) for p in paths])
def writegb(name,role,geo):
    f='remi42C-'+name+'.gbr'
    scope['gerber'](f,role,flip(geo))
    back=flip(shapes(GerberFile.open(gbr/f)))
    check(geo.symmetric_difference(back).area<.008,f)
    return back
for name in ['remi-NPTH.drl','remi-Edge_Cuts.gbr']:
    with ZipFile(archive) as z:(gbr/name).write_bytes(z.read(name))
base=writegb('B_Cu','Copper,L2,Bot',base)
audit(base)
check(flip(cu).difference(base).intersection(tracks).area<.001,'track loss')
print('PASS revised copper 48 groups and ground erosion. Ground pour removed mm2',round(cu.area-base.area,2),flush=True)
# Metric GRBL preview. All stages on copper side, board lower left X10 Y10.
jobs=out/'GRBL_SIMULATION_ONLY';jobs.mkdir(exist_ok=True)
def xy(p):return f'X{p[0]+10:.4f} Y{p[1]+10:.4f}'
def program(file,tool,paths,depths,feed,plunge,tabs=False):
    code=['(REMI 42C SIMULATION ONLY - VERIFY SETUP FIRST)','('+tool+')','(COPPER UP USB FAR EDGE - G54 Z0 TOP - MM)','G21 G90 G17 G94 G54','M5','G0 Z5.000','M3 S10000','G4 P2']
    pos=(0,0)
    paths=paths.copy()
    while paths:
        p=paths.pop(min(range(len(paths)),key=lambda i:dist(pos,paths[i][0])))
        pos=p[-1]
        code+=['G0 '+xy(p[0])]
        for depth in depths:
            code+=['G1 Z%.4f F%d'%(-depth,plunge)]
            if len(p)>1:
                code+=['G1 '+xy(pt)+(f' F{feed}' if j==0 else '') for j,pt in enumerate(p[1:])]
            if p[-1]!=p[0]: assert len(depths)==1
        code+=['G0 Z5.000']
    code+=['M5','M30']
    (jobs/(file+'.nc')).write_text('\n'.join(code)+'\n')
    print(file,len(code),'lines',flush=True)
iso=rings(view.buffer(.17).difference(base.buffer(.104,quad_segs=16)),.081)
program('01_clear_copper','0.20 MM FLAT END MILL',iso,[.065],100,35)
for num,name,items in [(2,'text',[a for _,a in marks]),(3,'logos',logos)]:
    a=unary_union(items)
    geo=writegb('B_Engrave_'+name,'Other,Engrave'+name, a)
    check(view.contains(geo) and geo.distance(base)>.44,'engraving placement')
    print(name,'nominal gap',geo.distance(base))
    paths=rings(geo.buffer(.006).buffer(-.05),.06)
    program(f'0{num}_engrave_{name}','0.10 MM EFFECTIVE CUT WIDTH AT Z MINUS 0.12',paths,[.12],100,30)
for i,d in enumerate(sorted({d for x,y,d in actual})):
    program(f'0{i+4}_drill_{d:.1f}mm',f'{d:.1f} MM DRILL',[[(53-x,y)] for x,y,k in actual if k==d],[1.75],0,70)
win=flip(window).buffer(-.5,quad_segs=24)
depths=[.3,.6,.9,1.2,1.5,1.75]
program('08_antenna_window','1 MM PLUNGE END MILL',[list(win.exterior.coords)],depths,130,40)
edge=Polygon(view.exterior).buffer(.5,quad_segs=24).exterior
# Four tabs at y20/70 on long edges, 3mm long plus bit diameter, 0.4mm thick.
cuts=sorted(edge.project(Point(x,y)) for x in [-.5,53.5] for y in [20,70])
assert min(cuts)>2 and cuts[-1]+2<edge.length
segments=[list(substring(edge,a+2,b-2).coords) for a,b in zip(cuts,cuts[1:])]
segments.append(list(substring(edge,cuts[-1]+2,edge.length).coords)+list(substring(edge,0,cuts[0]-2).coords)[1:])
program('09_profile_tabs','1 MM PLUNGE END MILL',[list(edge.coords)],depths[:4],130,40)
program('10_finish_leave_tabs','1 MM PLUNGE END MILL',segments,[1.5],130,40)
program('11_finish_through','1 MM PLUNGE END MILL',segments,[1.75],130,40)
def readjob(i):
    chains=[];z=0; pos=None
    for line in next(jobs.glob(f'{i:02}_*.nc')).read_text().splitlines():
        if line.startswith(('G0 Z','G1 Z')):
            z=float(line.split()[1][1:])
            if z<0:chains.append((z,[pos]))
        if line.startswith(('G0 X','G1 X')):
            pos=tuple(round(float(k[1:])-10,4) for k in line.split()[1:3])
            assert -1<pos[0]<54 and -1<pos[1]<91
            if line.startswith('G0'):assert z==5
            else:
                assert z<0
                chains[-1][1].append(pos)
    return chains
def sweep(i,r):return swept([p for z,p in readjob(i)],r)
drilled=Counter(coord(53-p[0][0],p[0][1],d) for i,d in enumerate([.8,1.,1.2,2.2],4) for z,p in readjob(i) if z==-1.75)
assert drilled==actual
for i in [8,9,10,11]:
    assert sweep(i,.5).distance(base)>.59
assert max(abs(Point(q).distance(flip(window).boundary)-.5) for _,p in readjob(8) for q in p)<.002
assert len(readjob(11))==4 and len(readjob(10))==4
print('PASS 98 drills and profile, antenna window, 4 tab breaks',flush=True)
removed=sweep(1,.1)
remain=view.difference(removed)
print('remaining',len(remain.geoms),'extra copper area',remain.difference(base).area,'lost',base.difference(remain).area,flush=True)
real=unary_union([a for a in remain.geoms if a.intersects(base)])
audit(real)
print('PASS simulated 48 copper groups after machining',flush=True)
inks=[sweep(i,.05) for i in [2,3]]
for a in inks:
    print('clearance to any copper',a.distance(remain),'to connected copper',a.distance(real),'to tracks and pads',a.distance(tracks))
print('islands',sorted([(p.area,p.bounds) for p in remain.geoms if not p.intersects(base)],reverse=True)[:3])
check(len(remain.geoms)==48 and base.difference(remain).area<.0001,'copper result')
check(all(a.distance(remain)>.44 and view.contains(a) for a in inks),'engraving clearance')
assert inks[0].disjoint(inks[1])
for a in artwork:
    check(a.intersection(unary_union(inks)).area/a.area>.85,'art loss '+str(a.bounds))
for i,a in enumerate(inks):
    for _,p in readjob(i+2):assert view.contains(LineString(p))
plt=scope['plt']
fig,ax=plt.subplots(figsize=(5.3,9))
fig.subplots_adjust(0,0,1,1)
def paint(g,col):
    from matplotlib.path import Path as M
    from matplotlib.patches import PathPatch
    from shapely.geometry.polygon import orient
    for q in get_parts(g):
        if q.area<.00001:continue
        q=orient(q)
        ax.add_patch(PathPatch(M.make_compound_path(*[M(r.coords) for r in [q.exterior,*q.interiors]]),facecolor=col,edgecolor='none'))
paint(view,'#1e3642');paint(remain,'#de975c')
paint(inks[0],'#fcf8e3');paint(inks[1],'#63edd1')
for x,y,d in actual:paint(Point(53-x,y).buffer(d/2),'#fffefa')
ax.axis('off');ax.set(xlim=(0,53),ylim=(0,90),aspect='equal')
fig.savefig(out/'copper-up.png',dpi=300)
