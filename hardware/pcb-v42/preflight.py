# /// script
# requires-python = ">=3.11"
# dependencies = ["shapely>=2","gerbonara==1.5.0"]
# ///
"""Check fabricated mask, print, pad access and continuity. Run after building."""
from verify_fab import *
from shapely.geometry import box
import csv
rear=shapes(layers['B_Mask'])
front=shapes(layers['F_Mask'])
for side,mask in [('B',rear),('F',front)]:
    silk=shapes(layers[side+'_Silkscreen'])
    check(not silk.intersects(mask),side+' silk overlap')
    for x,y,d in actual:
        check(mask.covers(Point(x,y).buffer(d/2)),f'{side} drill masked {x} {y}')
bodies={'S3':box(.8,32.3,28.8,88.5),'CHG':box(33.7,61.5,50.9,89.5),
'AMP':box(32.66,33.89,51.71,51.67),'KNOB':box(17.5,3.5,42.5,21.5),'C1':Point(46.35,28.6).buffer(4)}
screws=unary_union([Point(x,y).buffer(2.4) for x,y,d in actual if d==2.2])
left='GND GND 19 20 21 47 48 45 0 35 36 37 38 39 40 41 42 2 1 RX TX GND'.split()
right='GND 5V 14 13 12 11 10 9 46 3 8 18 17 16 15 7 6 5 4 RST 3V3 3V3'.split()
rows=[]; early=[]; count=0
for n,net,x,y,w,h,d in data['pads']:
    r=min(w,h)/2
    a,b=w/2-r,h/2-r
    pad=LineString([(x-a,y-b),(x+a,y+b)]).buffer(r,quad_segs=32)
    check(rear.covers(pad) and cu.buffer(.006).covers(pad),n+' pad blocked or incomplete')
    check(not pad.intersects(screws),n+' screw')
    part,pin=n.split('.')
    group=next(g for g in groups if n in g)
    job='rear SMD' if not d else 'insert from front'
    if part=='TP':job='probe only'
    if part=='S3':pin=(left if pin.startswith('b') else right)[int(pin.lstrip('b'))]
    if len(group)==1:job='isolated land, no external jumper'
    if d and part not in bodies:
        count+=1
        under=[k for k,g in bodies.items() if pad.intersects(g)]
        if under:
            early.append(n);job='prewire from rear under '+','.join(under)
        if n=='PWR.GND':job='spare protected return'
    rows.append([n,pin,net,round(x,3),round(y,3),d,job,' '.join(sorted(group-{n}))])
for x,y,d in data['holes']:
    rows.append(['mount' if d>2 else 'S3 clearance','' if d>2 else right[round((86.92-y)/2.54)],'',x,round(y,3),d,'no solder',''])
check(count==33 and len(early)==15 and all(n.split('.')[0] in ('IN','BOOST','CAM','LT') for n in early),'unexpected wire coverage')
with open(here/'pin-audit.csv','w',newline='') as f:
    out=csv.writer(f);out.writerow(['Carrier ID','Terminal / S3 GPIO','Net','Front X mm','Front Y mm','Drill mm','Assembly','Same bare copper, excluding self']);out.writerows(rows)
print('PASS 105 rear lands fully open in mask, no silk over mask openings, no screw overlap at 4.8 mm head OD')
print('33 wire holes including spare PWR.GND. Prewire these 15 from rear:',*early)
# Pin order is specified independently of the generator and of network grouping.
orders={
 'AMP':('LRC BCLK DIN GAIN SD GND 3V3',[(35.2,50.4-i*2.54) for i in range(7)]),
 'CHG':('GND BAT- BAT+ OUT+',[(x,63.5) for x in [35.3,37.84,46.76,49.3]]),
 'PWR':('GND BAT- BAT+ OUT+',[(x,60) for x in [35.3,38.8,42.3,45.8]]),
 'KNOB':('CLK DT SW 3V3 GND',[(39.5,17.58-i*2.54) for i in range(5)]),
 'MIC':('3V3 GND LR MSCK MWS MSD',[(30.65+i*2,28) for i in range(6)]),
 'TFT':('GND LED 3V3 SCK SDA A0 RST CS',[(31.6,86.92-i*2.54) for i in range(8)])}
for ref,(names,pts) in orders.items():
    have={n.split('.')[1]:(round(x,3),round(y,3)) for n,_,x,y,*_ in data['pads'] if n.startswith(ref+'.')}
    check(have==dict(zip(names.split(),[(round(x,3),round(y,3)) for x,y in pts])),ref+' order')
for i in range(22):
    for x,prefix in ((27.5,'S3.'),(2.1,'S3.b')):
        if x==27.5 and i in [2,8,9,19]:
            check((x,round(86.92-2.54*i,5),1.) in {coord(*p) for p in data['holes']},'S3 bare')
        else:
            check(any(n==prefix+str(i) and (x,round(86.92-2.54*i,5),1.)==coord(u,v,d) for n,_,u,v,_,_,d in data['pads']),'S3 pin')
for f in (here/'model').glob('*.svg'):
    check(f.read_bytes()==(here/'case/project'/(f.name+'.txt')).read_bytes(),'CAD artwork mismatch '+str(f))
print('PASS S3 44 positions and AMP, KNOB, CHG, PWR, MIC, TFT carrier orders. CAD artwork matches.')
print('NOT BENCH TESTED. Module dimensions, polarity, harness routing, operating current and USB isolation need physical verification.')
