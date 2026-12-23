"""Run python3 check_fit.py --sync to regenerate drills, then omit --sync to verify."""
import argparse
import json
import math
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
PROJECT = HERE / "project"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--sync", action="store_true")
parser.add_argument("--pads", type=Path, default=HERE.parent / "model/pads.json")
args = parser.parse_args()
data = json.loads(args.pads.read_text())


def require(condition, detail):
    if not condition:
        raise SystemExit(f"FAIL {detail}")


def xy(x, y):
    return round(x, 5), round(y, 5)


require((data["W"], data["H"]) == (53, 90), "envelope")
groups = {0.8: "thin_wire", 1.0: "pin", 1.2: "wire", 2.2: "screw"}
drills = {d: [] for d in groups}
wires = {}
c2 = []
for name, net, x, y, w, h, d in data["pads"]:
    require(not name.startswith("S3.a"), name)
    if name.startswith("C2."):
        c2.append((x, y))
    if d:
        drills[d].append(xy(x, y))
    if name.split(".")[0] in {"BOOST", "PWR", "IN", "CAM", "LT"}:
        wires[name] = (x, y, d)
for x, y, d in data["holes"]:
    drills[d].append(xy(x, y))
all_xy = [pt for row in drills.values() for pt in row]
require(len(set(all_xy)) == len(all_xy), "duplicate drill")
require(set(drills[2.2]) == {(5, 5), (48, 5), (49.6, 59.3)}, "posts")
s3 = (PROJECT / "s3.part.txt").read_text()
for x in (2.1, 27.5):
    require(f"row(from: [{x}, 33.58], to: [{x}, 86.92], count: 22)" in s3, "S3 CAD pins")
    for i in range(22):
        require(xy(x, 86.92 - i * 2.54) in drills[1], f"S3 {x} pin {i}")
require(len(c2) == 2 and xy(*[sum(v)/2 for v in zip(*c2)]) == (37.9, 36.71),
        "C2 centering")
barrier = (PROJECT / "barrier.part.txt").read_text()
slots = [json.loads("[" + row.replace("to: ", "").replace("width: ", "") + "]") for row in re.findall(
    r"slot\(from: (\[.*?\], to: \[.*?\], width: [\d.]+)\)", barrier)]
require("rect(18.4, 7, center: [14.6, 35.2], corner: 1)" in barrier, "cable cut")
require(len(wires) == 19, "wire pad count")
margins = []
for name, (x, y, d) in wires.items():
    if name.startswith(("CAM.", "LT.")):
        # Signed distance to the rounded cable opening, positive inside.
        dx, dy = abs(x - 14.6) - 8.2, abs(y - 35.2) - 2.5
        gap = 1 - math.hypot(max(dx, 0), max(dy, 0)) - min(max(dx, dy), 0)
    else:
        gap = max(width / 2 - math.dist((x, y), [max(lo, min(hi, v))
                  for lo, hi, v in zip(a, b, (x, y))]) for a, b, width in slots)
    margins.append(gap - d / 2)
    require(margins[-1] >= 0.3, f"{name} wire clearance")
path = PROJECT / "board.part.txt"
updated = path.read_text()
left, bottom, right, top, radius = data["window"]
width, height = xy(right - left, top - bottom)
center = list(xy((left + right) / 2, (bottom + top) / 2))
require(left > 5 and top < 33.3, "antenna opening overlaps camera harness")
window = (f"  sketch rf_plan on plate.top {{ outline = rect({width}, {height}, "
          f"center: {center}, corner: {radius}) }}")
updated, count = re.subn(r"  sketch rf_plan .*", window, updated)
require(count == 1, "missing antenna window")
for d, kind in groups.items():
    line = f"  {kind}_holes = hole(plate.top, at: {json.dumps(drills[d])}, d: {d})"
    updated, count = re.subn(f"  {kind}_holes = .*", line, updated)
    require(count == 1, f"missing group {kind}")
if args.sync:
    path.write_text(updated)
require(updated == path.read_text(), "stale drill list, run with --sync")
print(f"PASS {len(all_xy)} drills, 25.4 mm S3 rows, 3 posts, {len(wires)} wire pads, minimum opening margin {min(margins):.2f} mm")

# Check the exposed component-side wire ends, not just the PCB drill pattern.
# Use conservative, square-cornered footprints for the mounted parts.
parts = {}
for name in ('s3','knob_board','amp','screen','charger'):
    source=(PROJECT/f'{name}.part.txt').read_text()
    w,h,cx,cy=map(float,re.search(r'sketch plan .*?rect\(([\d.]+), ([\d.]+), center: \[([\d.]+), ([\d.]+)\]',source).groups())
    parts[name]=(cx-w/2,cy-h/2,cx+w/2,cy+h/2)
    if name=='knob_board':
        require('row(from: [39.5, 7.42], to: [39.5, 17.58], count: 5)' in source,'encoder pin row')
        for i in range(5):
            require(xy(39.5,7.42+2.54*i) in drills[1],'KY-040 pin position')
cap=(PROJECT/'capacitor.part.txt').read_text()
diam,cx,cy=map(float,re.search(r'sketch can .*?circle\(d: ([\d.]+), center: \[([\d.]+), ([\d.]+)\]',cap).groups())
cap_legs=re.findall(r'circle\(d: 0.6, center: \[([\d.]+), ([\d.]+)\]',cap)
require(len(cap_legs)==2 and all(xy(float(x),float(y)) in drills[1] for x,y in cap_legs),'C1 lead positions')

def clearance(x,y,rect):
    l,b,r,t=rect
    return math.hypot(max(l-x,0,x-r),max(b-y,0,y-t))

row=sorted((x,y,n[4:],max(w,h)/2) for n,_,x,y,w,h,d in data['pads'] if n.startswith('MIC.'))
require([n for x,y,n,r in row]==['3V3','GND','LR','MSCK','MWS','MSD'],'microphone order')
access=[]
for i,(x,y,n,r) in enumerate(row):
    require(xy(x,y)==xy(30.65+2*i,28),'microphone pitch')
    lead=(PROJECT/('lead_'+['vcc','gnd','lr','sck','ws','sd'][i]+'.part.txt')).read_text()
    require(f'[[{x}, 28, -1]' in lead,'microphone lead entry')
    keep=min(math.hypot(x-cx,y-cy)-diam/2, *(clearance(x,y,p) for p in parts.values()))
    require(keep>=1.5, f'{n} has no straight 3 mm insertion path')
    access.append(keep-r)
gap=min(clearance(x,y,parts['knob_board'])-r for x,y,n,r in row)
require(gap>=5.0,'encoder obstructs the microphone')
print(f'PASS 6 microphone leads, 3 mm access diameter, {min(access):.2f} mm minimum pad-to-body gap, {gap:.2f} mm pad-to-encoder gap')
# Separate wire per YSF Lab microphone terminal, including channel select.
terminals = {'lr':[10.04,18.81], 'sck':[4.96,18.81], 'ws':[7.5,18.81],
             'vcc':[7.5,11.19], 'gnd':[4.96,11.19], 'sd':[10.04,11.19]}
mic = (PROJECT/'mic.part.txt').read_text()
lands = json.loads(re.search(r'terminals = hole\(contacts.top, at: (.*), d: 1\)',mic)[1])
require(sorted(lands)==sorted(terminals.values()),'six microphone terminals')
for key,pt in terminals.items():
    lead = (PROJECT/f'lead_{key}.part.txt').read_text()
    points = json.loads(re.search('along: (.*), d:',lead)[1])
    require(points[-1] == pt+[13.8], 'wrong microphone endpoint '+key)
print('PASS six separate leads to six microphone terminals, including L/R')
