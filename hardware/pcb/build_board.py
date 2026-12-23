# /// script
# requires-python = ">=3.11"
# dependencies = ["shapely>=2", "matplotlib"]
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

pads, holes, label = [], [], []           # pads: name, net, x, y, sx, sy, drill
def pad(name, net, x, y, sx=2.0, sy=1.7, d=1.0): pads.append((name, net, x, y, sx, sy, d))
def hole(x, y, d=1.1): holes.append((x, y, d))

# ---- ESP32-S3, USB at the top. The signal row is on the right.
SX = 27.5; sy = lambda i: 84.7 - P * i
ROW = ["GND", "5V", None, "SCK", "SDA", "A0", "RST", "CS", None, None, "SW", "DT", "CLK",
       "DIN", "BCLK", "LRC", "MSD", "MWS", "MSCK", None, "3V3", "3V3"]
for i, net in enumerate(ROW):
    if net is None: hole(SX, sy(i), 1.0)
    else: pad(f"S3.{i}", net, SX, sy(i), 1.55 if 13 <= i <= 21 else 2.2, 1.5 if i >= 20 else 1.6)
CAMNET = {15: "CCS", 16: "CCLK", 17: "CDAT", 18: "CCMD"}   # the camera link; the rest of this row only holds the board
for i in range(22):                       # 22.86 or 25.4 mm wide both fit
    a, b = (CAMNET[i],) * 2 if i in CAMNET else (f"nc_a{i}", f"nc_b{i}")
    pad(f"S3.a{i}", a, SX - 22.86, sy(i), 1.7, 1.7); pad(f"S3.b{i}", b, SX - 25.4, sy(i), 1.7, 1.7)

JX, MX = 31.6, 35.2
for net, y in zip(["GND", "3V3", "3V3", "SCK", "SDA", "A0", "RST", "CS"], [sy(i) for i in range(8)]):
    pad("TFT." + ("LED" if y == sy(1) else net), net, JX, y, 2.0, 1.6)
AMP = 50.9
for k, net in enumerate(["3V3", "GND", None, None, "DIN", "BCLK", "LRC"]):
    if net is None: hole(MX, AMP - P * k, 1.0)
    else: pad("AMP." + net, net, MX, AMP - P * k, 1.55, 1.6)
for k, net in enumerate(["MSD", "MWS", "MSCK", "GND", "3V3"]): pad("MIC." + net, net, MX, 32.4 - P * k, 2.0, 1.6)
KX, KY, EX = W / 2, 14.0, W / 2 + 17.6    # knob centre, knob board pins
for k, net in enumerate(["CLK", "DT", "SW", "3V3", "GND"]): pad("KNOB." + net, net, EX, KY + 2 * P - P * k, 2.0, 1.6)
CX = 42.3                                 # charger centre
for net, dx in (("OUT+", -7), ("BAT+", -3.5), ("BAT-", 3.5), ("GND", 7)): pad("CHG." + net, net, CX + dx, 63.5, 1.9, 1.9)
for name, net, x in (("PWR.OUT+", "OUT+", 35.3), ("PWR.BAT+", "BAT+", 38.8), ("PWR.BAT-", "BAT-", 42.3), ("PWR.GND", "GND", 45.8)):
    pad(name, net, x, 60.0, 2.2, 2.0, 1.2)
pad("BOOST.5V", "5V", 20.0, 76.0, 2.4, 2.4, 1.2); pad("BOOST.GND", "GND", 15.6, 76.0, 2.4, 2.4, 1.2)
for name, net, y in (("IN.SW2", "VSW", 68.0), ("IN.IN+", "VSW", 71.5), ("IN.IN-", "GND", 75.0)): pad(name, net, 40.6, y, 2.2, 2.0, 1.2)
# camera cable, and the scan lights' wires above it. Both leave through the barrier's window, clear of the battery
CAMX = {"CCMD": 6.9, "CDAT": 8.8, "CCLK": 10.7, "CCS": 12.5}
for net, x in CAMX.items(): pad("CAM." + net, net, x, 33.0, 1.4, 2.0, .8)
pad("CAM.GND", "GND", 17.5, 33.0, 2.0, 2.0, 1.0); pad("CAM.5V", "5V", 22.6, 33.0, 1.7, 2.0, 1.0)
for name, net, x in (("LT.13", "LIT", 15.25), ("LT.L-", "LK", 17.2), ("LT.L2", "LA2", 19.15), ("LT.L1", "LA1", 21.1)): pad(name, net, x, 36.7, 1.5, 2.0, .8)
# surface parts on the copper side (drill 0): 1206 resistors and a SOT-23 transistor
for name, low, high, x in (("R1", "LIT", "LB", 15.25), ("R2", "LA2", "5V", 19.15), ("R3", "LA1", "5V", 21.1)):
    pad(name + ".1", low, x, 40.0, 1.5, 1.2, 0); pad(name + ".2", high, x, 43.1, 1.5, 1.2, 0)
pad("Q1.B", "LB", 15.25, 47.0, .8, 1.0, 0); pad("Q1.E", "GND", 17.15, 47.0, .8, 1.0, 0); pad("Q1.C", "LK", 16.2, 44.9, .8, 1.0, 0)
pad("C1.+", "3V3", 46.0, 28.0, 1.65, 2.0); pad("C1.-", "GND", 42.5, 28.0, 2.0, 2.0)
MOUNT = [(5.0, 5.0), (W - 5.0, 5.0), (49.6, 59.3)]
for x, y in MOUNT: hole(x, y, 2.2)

# ---- tracks (net, width, points). Corners are rounded afterwards.
T = []
TRACK, SPACE = .45, .80
def t(net, *p, r=0.9): T.append((net, TRACK, p, r))
for i in range(3, 8): t(ROW[i], (SX, sy(i)), (JX, sy(i)))
g14 = (sy(1) - .8 + sy(2) + .5) / 2       # the way out between pins 5V and 14
t("3V3", (SX, sy(20)), (24.6, sy(20)), (24.6, 78)); t("3V3", (24.6, 77), (24.6, g14), (29.6, g14), (30.6, sy(2)), (JX, sy(2)))
t("3V3", (JX, sy(2)), (JX, sy(1)))
g3 = (sy(8) + sy(9)) / 2
t("3V3", (24.6, g3), (32.8, g3), (32.8, 56.95), (51.18, 56.95), (51.18, KY - P), (EX, KY - P))
t("SW", (SX, sy(10)), (31.43, sy(10)), (31.43, 55.69), (49.92, 55.69), (49.92, KY), (EX, KY))
t("DT", (SX, sy(11)), (30.15, sy(11)), (30.15, 54.43), (48.66, 54.43), (48.66, KY + P), (EX, KY + P))
t("CLK", (SX, sy(12)), (28.9, sy(12)), (29.95, 53.17), (47.4, 53.17), (47.4, KY + 2 * P), (EX, KY + 2 * P))
t("DIN", (SX, sy(13)), (33.87, sy(13)), (33.87, 40.74), (MX, 40.74), r=.5)
t("BCLK", (SX, sy(14)), (32.61, sy(14)), (32.61, 40.2), (33.87, 38.94), (33.87, 38.2), (MX, 38.2), r=.4)
t("LRC", (SX, sy(15)), (31.35, sy(15)), (31.35, 39.67), (32.61, 38.41), (32.61, 35.66), (MX, 35.66), r=.4)
t("MSD", (SX, sy(16)), (30.09, sy(16)), (30.09, 39.14), (31.35, 37.88), (31.35, 35), (33.95, 32.4), (MX, 32.4), r=.4)
t("MWS", (SX, sy(17)), (28.83, sy(17)), (28.83, 38.61), (30.09, 37.35), (30.09, 34.47), (33.55, 31.01), (33.55, 29.86), (MX, 29.86), r=.4)
t("MSCK", (SX, sy(18)), (27.5, 38.1), (28.83, 36.77), (28.83, 33.94), (32.29, 30.48), (32.29, 27.32), (MX, 27.32), r=.4)
t("3V3", (SX, sy(21)), (29.3, sy(21) - 1.8), (29.3, 22.24), (46.0, 22.24), (46.0, AMP), (MX, AMP))
t("5V", (SX, sy(1)), (20.0, sy(1)), (20.0, 70.0)); t("5V", (20.0, 70.5), (20.0, 70.0), (22.8, 67.2), (22.8, 33.0))
for i, net in CAMNET.items(): t(net, (SX - 25.4, sy(i)), (CAMX[net], sy(i)), (CAMX[net], 33.0))
t("GND", (13.83, 31.2), (13.83, 49.0))               # carries ground past the lights to the camera cable
t("VSW", (40.6, 68.0), (40.6, 71.5))
t("LIT", (15.25, 36.7), (15.25, 40.0)); t("LB", (15.25, 43.1), (15.11, 43.55), (15.11, 46.5), (15.25, 47.0))
t("LK", (16.42, 44.9), (17.2, 43.7), (17.2, 36.7), r=.3); t("LA2", (19.15, 36.7), (19.15, 40.0)); t("LA1", (21.1, 36.7), (21.1, 40.0))
t("5V", (19.15, 43.1), (19.15, 44.7), (22.8, 44.7)); t("5V", (21.1, 43.1), (21.1, 44.7))
t("OUT+", (35.3, 63.5), (35.3, 60.0)); t("BAT+", (38.8, 63.5), (38.8, 60.0)); t("BAT-", (45.8, 63.5), (42.3, 60.0))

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
pour = BOARD.buffer(-EDGE).difference(keepout).difference(drills.buffer(POUR)).difference(ANT)
pour = pour.difference(unary_union([Point(x, y).buffer(2.4) for x, y in MOUNT]))   # room for screw heads
pour = pour.buffer(-.2).buffer(.2)
seed = copper["GND"]
pour = unary_union([g for g in getattr(pour, "geoms", [pour]) if g.intersects(seed)])
# thermal gaps, so an iron can heat the ground pads
for n, net, x, y, sx, s_y, d in pads:
    if net == "GND":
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
    if copper[a].distance(BOARD.exterior) < EDGE - .06: bad.append(f"{a} to the edge: {copper[a].distance(BOARD.exterior):.2f}")
    if copper[a].intersection(ANT).area > .01: bad.append(f"{a} is beside the antenna")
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
front = [art("wordmark.png", 13.0, 9.6, 15.5), text("one-layer carrier  v2.1", 3.2, 9.9, .95),
         frame(.8, 26.4, 28.8, 89.4), frame(MX - 1.3, AMP - 17.1, MX + 16.6, AMP + 1.9), frame(CX - 8.5, 61.6, CX + 8.5, 89.4),
         frame(KX - 9.6, KY - 9.7, EX + 1.5, KY + 9.7), Point(KX, KY).buffer(3.5).exterior.buffer(.08), Point(44.25, 28).buffer(4.6).exterior.buffer(.08),
         text("ESP32-S3   USB up", 14.8, 87.4, 1.2, "c"), text("KNOB", KX, KY + 7.6, 1.1, "c"), text("CHARGER   USB up", CX, 87.4, 1.1, "c"),
         text("AMP", MX + 14.8, AMP - 14.6, 1.1, "r"), text("470 µF", 44.25, 30.6, .95, "c"), text("+", 47.7, 28.0, 1.2, "c"),
         text("MIC", MX - 1.7, 32.4, 1.0, "r"), text("SCREEN", JX - .3, 86.6, .8, "c")]
SHOW = {"MSD": "SD", "MWS": "WS", "MSCK": "SCK", "3V3": "3V3", "A0": "A0", "RST": "RESET"}
for n, net, x, y, *_ in pads:
    part, pin = n.split(".")
    if part in ("TFT", "AMP"): front.append(text({"3V3": "VCC" if part == "TFT" else "VIN"}.get(pin, SHOW.get(pin, pin)), x + (2.8 if part == "TFT" else 1.4), y, .95))
    if part == "MIC": front.append(text(SHOW.get(pin, pin), x + 1.4, y, .95))
    if part == "KNOB": front.append(text({"3V3": "+"}.get(pin, pin), x - 1.4, y, .95, "r"))
    if part == "PWR": front.append(text({"OUT+": "SW1", "GND": "GND"}.get(pin, pin.replace("-", "\u2013")), x, y - 1.75, .8, "c"))
back = [art("mascot.png", 13.5, 13.4, 61.0, mirror=True), text("battery side", 13.2, 50.0, 1.0, "c", True)]
back += [text("5V", 20.0, 78.1, 1.0, "c", True), text("GND", 15.6, 78.1, 1.0, "c", True), text("BOOST", 12.9, 76.0, 1.0, "l", True)]
back += [text("SW2", 42.3, 68.0, .9, "r", True), text("BOOST IN+", 42.3, 71.5, .9, "r", True), text("BOOST IN\u2013", 42.3, 75.0, .9, "r", True)]
for s_, x in (("U0R", 6.9), ("2", 8.8), ("14", 10.7), ("15", 12.5), ("GND", 17.5), ("5V", 22.6)): back.append(text(s_, x, 31.1, .8, "c", True))
for s_, x in (("13", 15.25), ("L\u2013", 17.2), ("L2", 19.15), ("L1", 21.1)): back.append(text(s_, x, 34.95, .7, "c", True))
for s_, x, y in (("1k", 15.25, 41.55), ("100", 19.15, 41.55), ("100", 21.25, 41.55), ("Q1", 18.6, 47.0)): back.append(text(s_, x, y, .65, "c", True))
back.append(text("CAM", 4.4, 28.6, 1.0, "r", True))
for n, net, x, y, *_ in pads:
    part, pin = n.split(".")
    if part == "PWR": back.append(text({"OUT+": "SW1", "BAT-": "BAT\u2013"}.get(pin, pin), x, y - 1.75, .8, "c", True))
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
c = [f"X{round(x*1e6)}Y{round(y*1e6)}" for x, y in BOARD.exterior.coords]
(OUT / "remi-Edge_Cuts.gbr").write_text("\n".join(["%TF.FileFunction,Profile,NP*%", "%FSLAX46Y46*%", "%MOMM*%", "%ADD10C,0.100*%", "D10*", "G01*", c[0]+"D02*", *[q+"D01*" for q in c[1:]], "M02*", ""]))
spots = [(x, y, d) for *_, x, y, _a, _b, d in [(p[0], p[2], p[3], p[4], p[5], p[6]) for p in pads if p[6]]] + holes
tools = sorted({d for *_, d in spots})
drl = ["M48", ";one copper layer: no hole is plated", "METRIC,TZ", *[f"T{i+1}C{d:.3f}" for i, d in enumerate(tools)], "%", "G90", "G05"]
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
for f, g in (("remi-B_Cu.gbr", allcu), ("remi-F_Silkscreen.gbr", front), ("remi-B_Mask.gbr", mask_b)):
    off = reread(OUT / f).symmetric_difference(g).area
    print(f, "differs from the design by", round(off, 3), "mm2");
    if off > .5: bad.append(f + " does not match the design")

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
    show(ax, m(BOARD), fc="#1C2A86")
    if side == "back": show(ax, m(allcu), fc="#2A3DB0"); show(ax, m(allcu.intersection(mask_b)), fc="#E3B94F")
    show(ax, m(front if side == "front" else back), fc="#FFFDF4"); show(ax, m(allholes), fc="#FFFDF4")
f.savefig(HERE / "board.png", dpi=300, facecolor="#FFFDF4"); plt.close(f)
f, ax = canvas(210, 297); x0, y0 = 20, 180
show(ax, at(BOARD.exterior.buffer(.1), x0, y0), fc="k"); show(ax, at(front, x0, y0), fc="k"); show(ax, at(allholes, x0, y0), fc="k")
show(ax, at(allcu.difference(allholes), x0+90, y0), fc="k"); show(ax, at(BOARD.exterior.buffer(.1), x0+90, y0), fc="k")
show(ax, box(20, 160, 120, 160.4), fc="k")
for s, x, y in (("Paper fit check, seen from the front. Lay your modules on it before you order.", 20, 285), ("Copper for toner transfer. Print as it is, ink against the copper.", 110, 278),
                ("This line must measure 100 mm. If it doesn't, print at 100 %.", 20, 154)): ax.text(x, y, s, fontproperties=fp, fontsize=8)
f.savefig(HERE / "print-1to1.pdf"); plt.close(f)
def svg(g, name):
    d = lambda r: "M" + "L".join(f"{x-W/2:.3f} {-(y-H/2):.3f}" for x, y in list(r.coords)[:-1]) + "Z"
    body = "".join(f'<path fill-rule="evenodd" d="{"".join(d(r) for r in [q.exterior, *q.interiors])}"/>' for q in polys(g))
    (HERE / "model").mkdir(exist_ok=True); (HERE / "model" / name).write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{-W/2} {-H/2} {W} {H}" width="{W}mm" height="{H}mm">{body}</svg>')
svg(allcu.difference(allholes).simplify(.03), "copper.svg"); svg(front.simplify(.03), "print_front.svg"); svg(back.simplify(.03), "print_back.svg"); svg(unary_union([oval(p[2], p[3], p[4], p[5]) for p in pads]).difference(allholes).simplify(.03), "pads.svg"); svg(BOARD.simplify(.01), "board.svg"); svg(art("mascot.png", 25.0, KX, 57.0).simplify(.03), "mascot.svg")
(HERE / "model/pads.json").write_text(json.dumps({"W": W, "H": H, "pads": pads, "holes": holes}))
if bad: raise ValueError("\n".join(bad))
with zipfile.ZipFile(HERE / "remi-board-gerbers.zip", "w", zipfile.ZIP_DEFLATED) as z:
    for f in sorted(OUT.glob("remi-*")): z.write(f, f.name)

case = HERE / "case/project"
if case.is_dir():
    for source in (HERE / "model").glob("*.svg"):
        (case / (source.name + ".txt")).write_bytes(source.read_bytes())
print("All checks pass")
