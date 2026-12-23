# /// script
# requires-python = ">=3.11"
# dependencies = ["shapely>=2", "matplotlib", "reportlab"]
# ///
"""Remi carrier board, one copper layer. Run: uv run build_board.py
Millimetres, seen from the FRONT (parts side). Copper and solder are on the BACK.
Writes Gerbers, a drill file, a 1:1 PDF and model artwork, and stops if a check fails."""
import json, math, pathlib, re, zipfile
from shapely.geometry import LineString, Point, Polygon, MultiPolygon, box
from shapely.ops import unary_union
from shapely import affinity

HERE = pathlib.Path(__file__).parent
OUT = HERE / "fab"; OUT.mkdir(exist_ok=True)
W, H, P = 53.0, 90.0, 2.54
CLEAR, POUR, EDGE = 0.30, 0.40, 0.60      # copper gap, gap round the ground area, copper to board edge

# ---- outline: continuous-curvature corners (superellipse), not plain arcs
def outline(w, h, r=6.0, n=2.6, steps=24):
    pts = []
    for cx, cy, a0 in ((w - r, h - r, 0), (r, h - r, 90), (r, r, 180), (w - r, r, 270)):
        for k in range(steps + 1):
            a = math.radians(a0 + 90 * k / steps); c, s = math.cos(a), math.sin(a)
            pts.append((cx + r * math.copysign(abs(c) ** (2 / n), c), cy + r * math.copysign(abs(s) ** (2 / n), s)))
    return Polygon(pts)
BOARD = outline(W, H)

# Top is the module side. Bottom is the only conductor layer.
WINDOW = box(6.8, 26.6, 22.7, 30.9).buffer(1.2, quad_segs=24)
BOARD = BOARD.difference(WINDOW)

def include(filename):
    path = HERE / filename
    exec(compile(path.read_text(), str(path), 'exec'), globals())

include("routing.py")

# Keep probe lands directly on the trunks, with no extra branches.
probes = [("3V3", 24.6, 63), ("5V", 22.8, 59), ("GND", 20.8, 55)]
for net, x, y in probes: pad("TP." + net, net, x, y, 1.65, 1.65, 0)
# 1206 ceramic at the MAX98357A power header.
pad("C2.1", "3V3", 37.9, 35.16, 1.5, 1.2, 0)
pad("C2.2", "GND", 37.9, 38.26, 1.5, 1.2, 0)

def rounded(pts, r):
    out = [pts[0]]
    for a, b, c in zip(pts, pts[1:], pts[2:]):
        ab, bc = math.dist(a, b), math.dist(b, c)
        u = ((a[0]-b[0])/ab, (a[1]-b[1])/ab); v = ((c[0]-b[0])/bc, (c[1]-b[1])/bc)
        turn = math.pi - math.acos(max(-1, min(1, u[0]*v[0] + u[1]*v[1])))
        d = min(r * math.tan(turn / 2), ab / 2, bc / 2)
        s, e = (b[0]+u[0]*d, b[1]+u[1]*d), (b[0]+v[0]*d, b[1]+v[1]*d)
        out += [((1-q)**2*s[0]+2*q*(1-q)*b[0]+q*q*e[0], (1-q)**2*s[1]+2*q*(1-q)*b[1]+q*q*e[1]) for q in (k/8 for k in range(9))]
    return LineString(out + [pts[-1]])
def oval(x, y, sx, sy):
    r, dx, dy = min(sx, sy) / 2, max(0, sx - sy) / 2, max(0, sy - sx) / 2
    return LineString([(x-dx, y-dy), (x+dx, y+dy)]).buffer(r) if dx or dy else Point(x, y).buffer(r, 24)

copper = {}
for n, net, x, y, sx, s_y, d in pads: copper.setdefault(net, []).append(oval(x, y, sx, s_y))
lines = [(net, w, rounded(p, r)) for net, w, p, r in T]
for net, w, l in lines: copper.setdefault(net, []).append(l.buffer(w / 2))
copper = {k: unary_union(v) for k, v in copper.items()}
drills = unary_union([Point(x, y).buffer(d / 2) for x, y, d in holes])
ANT = box(0, 19.5, 27.8, 30.4)            # no copper beside the S3's antenna
others = unary_union([g for k, g in copper.items() if k != "GND"])
# The ground plane passes between the two 3V3 pads. Keep the regular pour
# setback elsewhere and at least CLEAR around the pads in this narrow opening.
keepout = others.buffer(POUR).difference(box(23, 30, 34, 36)).union(others.buffer(CLEAR + .005, quad_segs=32))
pour = BOARD.buffer(-EDGE - .002).difference(keepout).difference(drills.buffer(POUR)).difference(ANT)
pour = pour.difference(unary_union([Point(x, y).buffer(2.4) for x, y in MOUNT]))   # room for screw heads
pour = pour.buffer(-.2).buffer(.2)
seed = copper["GND"]
pour = unary_union([g for g in getattr(pour, "geoms", [pour]) if g.intersects(seed)])
# thermal gaps, so an iron can heat the ground pads
for n, net, x, y, sx, s_y, d in pads:
    if net == "GND" and n not in ("AMP.GND", "TP.GND", "MIC.GND", "MIC.LR"):
        ring = oval(x, y, sx + .8, s_y + .8).difference(oval(x, y, sx, s_y))
        pour = pour.difference(ring.difference(box(x-9, y-.35, x+9, y+.35)).difference(box(x-.35, y-9, x+.35, y+9)))
copper["GND"] = unary_union([seed, pour])

# ---- checks
bad = []
# Measure edge-to-edge between different nets before pads and plane are added.
track_gap = min(l.distance(m) - (w + v) / 2
                for i, (a, w, l) in enumerate(lines)
                for b, v, m in lines[i+1:] if a != b)
if track_gap < SPACE - 1e-6:
    bad.append(f"Track spacing {track_gap:.4f} mm below {SPACE} mm")
if any(w != TRACK for _, w, _ in lines):
    bad.append(f"All tracks must be {TRACK} mm wide")
if "I2S_STD_SLOT_LEFT" not in (HERE / "../firmware/Remi_Device/voice.cpp").read_text():
    bad.append("MIC.LR is strapped low. Check the I2S slot in voice.cpp.")
names = list(copper)
gap = 9
for i, a in enumerate(names):
    parts = getattr(copper[a], "geoms", [copper[a]])
    s3v3 = [Point(SX, sy(i)) for i in (20, 21)]     # the S3 joins its two 3V3 pins, so each piece needs one
    joined = a == "3V3" and len(parts) == 2 and all(any(g.contains(q) for q in s3v3) for g in parts)
    if len(parts) != 1 and not joined: bad.append(f"net {a} is in {len(parts)} pieces: {[tuple(round(v,1) for v in g.bounds) for g in parts][:4]}")
    for b in names[i+1:]:
        q = copper[a].distance(copper[b]); gap = min(gap, q)
        if q < CLEAR - 1e-6: bad.append(f"{a} to {b}: {q:.2f} mm")
    if copper[a].distance(drills) < .28: bad.append(f"{a} to a bare hole: {copper[a].distance(drills):.2f} mm")
    if copper[a].distance(BOARD.boundary) < EDGE - 1e-6: bad.append(f"{a} to the edge: {copper[a].distance(BOARD.boundary):.2f}")
    if copper[a].intersection(ANT).area > .00001: bad.append(f"{a} is beside the antenna")
ring = min((min(p[4], p[5]) - p[6]) / 2 for p in pads if p[6])
want = {"3V3": 8, "GND": 11, "5V": 5}
for net, n in want.items():
    got = sum(p[1] == net for p in pads)
    if got < n: bad.append(f"{net} has {got} pads")
# the firmware's pin map: the S3 row, from the USB end
GPIO = ["GND", "5V", 14, 13, 12, 11, 10, 9, 46, 3, 8, 18, 17, 16, 15, 7, 6, 5, 4, "RST", "3V3", "3V3"]
cfg = (HERE / "../firmware/Remi_Device/config.h").read_text().split("PIN_MIC_SCK")[1]
cfg = "PIN_MIC_SCK" + cfg
for net, key in dict(MSCK="MIC_SCK", MWS="MIC_WS", MSD="MIC_SD", LRC="I2S_LRC", BCLK="I2S_BCLK", DIN="I2S_DOUT", CLK="ENC_A", DT="ENC_B",
                     SW="ENC_SW", CS="TFT_CS", RST="TFT_RST", A0="TFT_DC", SDA="TFT_MOSI", SCK="TFT_SCK").items():
    pin = int(re.search(rf"PIN_{key}\s*=\s*(\d+)", cfg)[1])
    if GPIO[ROW.index(net)] != pin: bad.append(f"{net} is on GPIO{GPIO[ROW.index(net)]}, firmware wants {pin}")
LEFT = ["GND", "GND", 19, 20, 21, 47, 48, 45, 0, 35, 36, 37, 38, 39, 40, 41, 42, 2, 1, "RX", "TX", "GND"]   # DevKitC-1 order
for i, net in CAMNET.items():
    pin = int(re.search(rf"PIN_CAM_{dict(CCS='CS', CCLK='CLK', CDAT='DATA', CCMD='CMD')[net]}\s*=\s*(\d+)", cfg)[1])
    if LEFT[i] != pin: bad.append(f"{net} is on GPIO{LEFT[i]}, firmware wants {pin}")
print(f"{W} x {H} mm, {len(pads)} pads, minimum copper gap {gap:.3f}, smallest ring {ring:.2f}, track width {TRACK:.2f}, minimum track gap {track_gap:.3f} mm")
if bad: raise ValueError("\n".join(bad))

# ---- artwork: brand type and the mascot, as outlines
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.textpath import TextPath
from matplotlib.font_manager import FontProperties
from matplotlib.path import Path as MP
from matplotlib.patches import PathPatch
ROOT = HERE.parent.parent
FONT = ROOT / "mobile-app/assets/fonts/DMSans-SemiBold.ttf"
fp = FontProperties(fname=str(FONT))
def evenodd(rings):
    g = Polygon()
    for r in rings:
        if len(r) > 3:
            q = Polygon(r).buffer(0)
            if q.area > .002: g = g.symmetric_difference(q)
    return g
def winding(rings):                       # type: strokes may overlap, and holes run the other way round
    q = [Polygon(r) for r in rings if len(r) > 3]; way = max(q, key=lambda p: p.area).exterior.is_ccw
    return unary_union([p.buffer(0) for p in q if p.exterior.is_ccw == way]).difference(unary_union([p.buffer(0) for p in q if p.exterior.is_ccw != way]))
def text(s, x, y, h=1.1, anchor="l", mirror=False):
    p = TextPath((0, 0), s, size=h * 1.4, prop=fp); g = winding([list(map(tuple, r)) for r in p.to_polygons()])
    x0, _, x1, _ = g.bounds; g = affinity.translate(g, {"l": -x0, "r": -x1, "c": -(x0 + x1) / 2}[anchor], -h / 2)
    if mirror: g = affinity.scale(g, -1, 1, origin=(0, 0))
    return affinity.translate(g, x, y)
def art(name, width, cx, cy, mirror=False):
    """A one-colour PNG from the app's brand folder, traced."""
    im = plt.imread(ROOT / "mobile-app/assets/brand" / name); a = im[..., 3] if im.shape[2] == 4 else 1 - im[..., :3].mean(2)
    import numpy as np
    a = np.pad(a, 2); k = max(1, a.shape[1] // 700); a = a[::k, ::k]
    f = plt.figure(); cs = plt.contour(a, [.5]); segs = cs.allsegs[0]; plt.close(f)
    g = evenodd(sorted((list(map(tuple, q)) for q in segs), key=lambda q: -abs(Polygon(q).area) if len(q) > 3 else 0))
    x0, y0, x1, y1 = g.bounds; m = width / (x1 - x0)
    g = affinity.translate(affinity.scale(g, -m if mirror else m, -m, origin=((x0+x1)/2, (y0+y1)/2)), cx-(x0+x1)/2, cy-(y0+y1)/2)
    return g.simplify(.015)
def frame(x0, y0, x1, y1, r=1.2, w=.16): return box(x0+r, y0+r, x1-r, y1-r).buffer(r).exterior.buffer(w / 2)
include("legend.py")
for net, x, y in probes:
    back.append(text(net, x - 1.55, y, 1.14, "l", True))
back.append(text("TEST", 12.4, 59, 1.0, "c", True))
back.append(box(14.9, 54, 15.1, 64))
mask_f = unary_union([Point(p[2], p[3]).buffer(p[6] / 2 + .15) for p in pads if p[6]] + [Point(x, y).buffer(d / 2 + .1) for x, y, d in holes])
mask_b = unary_union([oval(p[2], p[3], p[4] + .1, p[5] + .1) for p in pads] + [Point(x, y).buffer(d / 2 + .1) for x, y, d in holes])
inside = BOARD.buffer(-.3)
front = unary_union(front).intersection(inside).difference(mask_f.buffer(.1)); back = unary_union(back).intersection(inside).difference(mask_b.buffer(.1))

# ---- factory files
def polys(g): return [q for q in getattr(g, "geoms", [g]) if q.geom_type == "Polygon" and q.area > 1e-4]
def gerber(name, function, g, polarity="Positive"):
    out = [f"%TF.FileFunction,{function}*%", f"%TF.FilePolarity,{polarity}*%", "%FSLAX46Y46*%", "%MOMM*%", "%ADD10C,0.100*%", "D10*", "G01*"]
    def region(r):
        c = [f"X{round(x*1e6)}Y{round(y*1e6)}" for x, y in r.coords]; out.extend(["G36*", c[0] + "D02*", *[q + "D01*" for q in c[1:]], "G37*"])
    for q in sorted(polys(g), key=lambda q: -Polygon(q.exterior).area):     # big shapes first: a hole may hold a smaller shape
        out.append("%LPD*%"); region(q.exterior)
        if q.interiors: out.append("%LPC*%"); [region(r) for r in q.interiors]
    (OUT / name).write_text("\n".join(out + ["M02*", ""]))
allcu = unary_union(list(copper.values()))
gerber("remi-B_Cu.gbr", "Copper,L2,Bot", allcu); gerber("remi-B_Mask.gbr", "Soldermask,Bot", mask_b, "Negative"); gerber("remi-F_Mask.gbr", "Soldermask,Top", mask_f, "Negative")
gerber("remi-F_Silkscreen.gbr", "Legend,Top", front); gerber("remi-B_Silkscreen.gbr", "Legend,Bot", back)
profile = ["%TF.FileFunction,Profile,NP*%", "%FSLAX46Y46*%", "%MOMM*%", "%ADD10C,0.100*%", "D10*", "G01*"]
for contour in [BOARD.exterior, *BOARD.interiors]:
    c = [f"X{round(x*1e6)}Y{round(y*1e6)}" for x, y in contour.coords]
    profile.extend([c[0]+"D02*", *[q+"D01*" for q in c[1:]]])
(OUT / "remi-Edge_Cuts.gbr").write_text("\n".join(profile + ["M02*", ""]))
spots = [(x, y, d) for *_, x, y, _a, _b, d in [(p[0], p[2], p[3], p[4], p[5], p[6]) for p in pads if p[6]]] + holes
tools = sorted({d for *_, d in spots})
drl = ["M48", ";one copper layer: no hole is plated", "METRIC,TZ", *[f"T{i+1}C{d:.3f}" for i, d in enumerate(tools)], "G90", "%", "G05"]
for i, d in enumerate(tools): drl += [f"T{i+1}", *[f"X{x:.3f}Y{y:.3f}" for x, y, q in spots if q == d]]
(OUT / "remi-NPTH.drl").write_text("\n".join(drl + ["M30", ""]))
# ---- read the copper file back and compare it with the design
def reread(path):
    g, cur, dark = Polygon(), [], True
    for l in path.read_text().splitlines():
        if l.startswith("%LP"): dark = l[3] == "D"
        elif l == "G36*": cur = []
        elif l.startswith("X"): m = re.match(r"X(-?\d+)Y(-?\d+)", l); cur.append((int(m[1])/1e6, int(m[2])/1e6))
        elif l == "G37*": q = Polygon(cur).buffer(0); g = g.union(q) if dark else g.difference(q)
    return g
for f, g in (("remi-B_Cu.gbr", allcu), ("remi-F_Silkscreen.gbr", front), ("remi-B_Mask.gbr", mask_b), ("remi-F_Mask.gbr", mask_f), ("remi-B_Silkscreen.gbr", back)):
    off = reread(OUT / f).symmetric_difference(g).area
    print(f, "differs from the design by", round(off, 3), "mm2");
    if off > .01: bad.append(f + " does not match the design")

# ---- pictures, 1:1 pages and outlines for the 3D model
def show(ax, g, **k):
    for q in polys(g):
        v, c = [], []
        for rg in [q.exterior, *q.interiors]: xy = list(rg.coords); v += xy; c += [MP.MOVETO] + [MP.LINETO]*(len(xy)-2) + [MP.CLOSEPOLY]
        ax.add_patch(PathPatch(MP(v, c), lw=0, **k))
def canvas(w, h, sheet=None):
    f = plt.figure(figsize=(w/25.4, h/25.4)); ax = f.add_axes([0, 0, 1, 1]); ax.set_xlim(0, w); ax.set_ylim(0, h); ax.axis("off"); return f, ax
at = lambda g, x, y: affinity.translate(g, x, y)
allholes = unary_union([Point(x, y).buffer(d/2, 16) for x, y, d in spots])
f, ax = canvas(2*W+18, H+12)
for side, dx in (("front", 6), ("back", W+12)):
    m = (lambda g: at(g, dx, 6)) if side == "front" else (lambda g: at(affinity.scale(g, -1, 1, origin=(W/2, 0)), dx, 6))
    show(ax, m(BOARD), fc="#153549")
    if side == "back": show(ax, m(allcu), fc="#205568"); show(ax, m(allcu.intersection(mask_b)), fc="#F5BE63")
    show(ax, m(front if side == "front" else back), fc="#FFFDF4"); show(ax, m(allholes), fc="#FFFDF4")
f.savefig(HERE / "board.png", dpi=300, facecolor="#FFFDF4"); plt.close(f)
include("inspection.py")
def svg(g, name):
    d = lambda r: "M" + "L".join(f"{x-W/2:.3f} {-(y-H/2):.3f}" for x, y in list(r.coords)[:-1]) + "Z"
    body = "".join(f'<path fill-rule="evenodd" d="{"".join(d(r) for r in [q.exterior, *q.interiors])}"/>' for q in polys(g))
    (HERE / "model").mkdir(exist_ok=True); (HERE / "model" / name).write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{-W/2} {-H/2} {W} {H}" width="{W}mm" height="{H}mm">{body}</svg>')
svg(allcu.difference(allholes).simplify(.03), "copper.svg"); svg(front.simplify(.03), "print_front.svg"); svg(back.simplify(.03), "print_back.svg"); svg(unary_union([oval(p[2], p[3], p[4], p[5]) for p in pads]).difference(allholes).simplify(.03), "pads.svg"); svg(Polygon(BOARD.exterior).simplify(.01), "board.svg"); svg(art("mascot.png", 25.0, KX, 57.0).simplify(.03), "mascot.svg")
(HERE / "model/pads.json").write_text(json.dumps({"W": W, "H": H, "pads": pads, "holes": holes, "window": [*WINDOW.bounds, 1.2]}))
if bad: raise ValueError("\n".join(bad))
with zipfile.ZipFile(HERE / "remi-v4.2-gerbers.zip", "w", zipfile.ZIP_DEFLATED) as z:
    for f in sorted(OUT.glob("remi-*")):
        item = zipfile.ZipInfo(f.name)
        z.writestr(item, f.read_bytes(), compress_type=zipfile.ZIP_DEFLATED)

case = HERE / "case/project"
if case.is_dir():
    for source in (HERE / "model").glob("*.svg"):
        (case / (source.name + ".txt")).write_bytes(source.read_bytes())
print("All checks pass")
