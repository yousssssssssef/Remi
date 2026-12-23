# /// script
# requires-python = ">=3.11"
# dependencies = ["shapely>=2", "gerbonara==1.5.0"]
# ///
"""Verify the actual ZIP, using an independent parser and explicit bare-board continuity groups."""
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile

from gerbonara import ExcellonFile, GerberFile
from shapely.geometry import Point, Polygon, LineString
from shapely.ops import unary_union, polygonize

here = Path(__file__).resolve().parent
archive = here / "remi-v4.2-gerbers.zip"
data = json.loads((here / "model/pads.json").read_text())
expected = """
S3.0 S3.b0 S3.b1 S3.b21 TFT.GND AMP.GND MIC.GND MIC.LR KNOB.GND CHG.GND PWR.GND BOOST.GND IN.IN- CAM.GND Q1.E C1.- TP.GND C2.2
S3.1 BOOST.5V CAM.5V R2.2 R3.2 TP.5V
S3.20 TFT.LED TFT.3V3 TP.3V3
S3.21 AMP.3V3 MIC.3V3 KNOB.3V3 C1.+ C2.1
S3.3 TFT.SCK
S3.4 TFT.SDA
S3.5 TFT.A0
S3.6 TFT.RST
S3.7 TFT.CS
S3.10 KNOB.SW
S3.11 KNOB.DT
S3.12 KNOB.CLK
AMP.GAIN
AMP.SD
S3.13 AMP.DIN
S3.14 AMP.BCLK
S3.15 AMP.LRC
S3.16 MIC.MSD
S3.17 MIC.MWS
S3.18 MIC.MSCK
S3.b15 CAM.CCS
S3.b16 CAM.CCLK
S3.b17 CAM.CDAT
S3.b18 CAM.CCMD
CHG.OUT+ PWR.OUT+
CHG.BAT+ PWR.BAT+
CHG.BAT- PWR.BAT-
IN.SW2 IN.IN+
LT.13 R1.1
LT.L- Q1.C
LT.L2 R2.1
LT.L1 R3.1
R1.2 Q1.B
"""
groups = {frozenset(line.split()) for line in expected.strip().splitlines()}
groups.update(frozenset([f"S3.b{i}"]) for i in (*range(2,15),19,20))

def check(ok, reason):
    if not ok:
        raise ValueError(reason)

def shapes(layer):
    shape = Polygon()
    for obj in layer.objects:
        region = Polygon(obj.outline).buffer(0)
        shape = shape.union(region) if obj.polarity_dark else shape.difference(region)
    return shape

with TemporaryDirectory() as temp, ZipFile(archive) as package:
    files = {"remi-"+k+".gbr" for k in ["B_Cu","B_Mask","F_Mask","B_Silkscreen","F_Silkscreen","Edge_Cuts"]}
    files.add("remi-NPTH.drl")
    check(Counter(package.namelist()) == Counter(files), "Unexpected layer list")
    for name in files:
        (Path(temp)/name).write_bytes(package.read(name))
    layers = {f[5:-4]: GerberFile.open(Path(temp)/f) for f in files if f.endswith(".gbr")}
    hits = ExcellonFile.open(Path(temp)/"remi-NPTH.drl").objects
cu = shapes(layers["B_Cu"])
edges = list(polygonize([LineString([(o.x1,o.y1),(o.x2,o.y2)]) for o in layers["Edge_Cuts"].objects]))
check(len(edges)==2, "Profile must have two closed contours")
board, window = sorted(edges, key=lambda g:-g.area)
check(board.bounds==(0,0,53,90) and len(board.interiors)==1 and window.bounds==(5.6,25.4,23.9,32.1), "Incorrect outline")
check(board.contains(cu) and board.boundary.distance(cu) >= .59999, "Routing clearance")
def coord(x,y,d):
    return round(x,5),round(y,5),round(d,5)
wanted = Counter(coord(x,y,d) for _,_,x,y,_,_,d in data["pads"] if d)
wanted.update(coord(*p) for p in data["holes"])
actual = Counter(coord(h.x,h.y,h.aperture.diameter) for h in hits)
check(actual == wanted and len(actual)==98, "Drill mismatch")
for x,y,d in actual:
    if (x,y,d) not in {coord(*p) for p in data["holes"]}:
        check(cu.contains(Point(x,y)) and cu.boundary.distance(Point(x,y)) >= d/2+.248, f"Annulus {x,y}")
    else:
        check(cu.distance(Point(x,y)) >= d/2+.278, f"Bare hole too close {x,y}")
etched = cu.difference(unary_union([Point(x,y).buffer(d/2,quad_segs=32) for x,y,d in actual]))
pieces = list(etched.geoms)
def connected(parts):
    result = []
    for part in parts:
        occupied = frozenset(n for n,_,x,y,w,h,d in data["pads"] if part.distance(Point(x,y)) <= d/2+.002)
        check(occupied, f"Floating copper island {part.bounds}")
        result.append(occupied)
    check(Counter(result)==Counter(groups), f"Unexpected bare-board groups {set(result)^groups}")
connected(pieces)
gap = min(a.distance(b) for i,a in enumerate(pieces) for b in pieces[i+1:])
check(gap >= .29999, "Copper gap")
ground = next(p for p in pieces if p.distance(Point(20.8,55)) < .001)
core = ground.buffer(-.20)
main = max(getattr(core, "geoms",[core]),key=lambda g:g.area)
for n,net,x,y,w,h,d in data["pads"]:
    if net=="GND": check(main.distance(Point(x,y)) <= d/2+.215, f"Narrow ground at {n}")
print(f"PASS · {len(hits)} holes · one bottom copper layer · perimeter and antenna window")
print(f"PASS · {len(pieces)} independent copper regions · {len(data['pads'])} pads · no shorts, opens or islands")
print(f"PASS · minimum copper gap {gap:.3f} mm · profile clearance {board.boundary.distance(cu):.3f} mm")
print("PASS · ground connectivity retained after 0.20 mm geometric erosion")
print("Gerber ZIP SHA-256", sha256(archive.read_bytes()).hexdigest())
