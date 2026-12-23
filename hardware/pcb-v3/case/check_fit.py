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
    require(f"row(from: [{x}, 31.36], to: [{x}, 84.7], count: 22)" in s3, "S3 CAD pins")
    for i in range(22):
        require(xy(x, 84.7 - i * 2.54) in drills[1], f"S3 {x} pin {i}")
require(len(c2) == 2 and xy(*[sum(v)/2 for v in zip(*c2)]) == (37.9, 49.35),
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
