REMI 4.2C   /   MECHANICAL ENGRAVING   /   53 x 90 mm
CNC prototype. GRBL simulation only. These are motion programs with real spindle
and plunge commands. Machine, stock, cutters and workholding are unconfirmed.
Do not run these NC files as supplied.

Use the 4.2C copper, artwork, profile and drills together. Do not mix these
engraving files with 4.2 factory copper. The new artwork occupies recesses in
the ground pour. Routing, hole locations and component connections are retained.
The original factory silkscreens and solder masks are excluded. The text is a
compact solder-side pin key. Some labels are grouped or abbreviated, and front
assembly frames, redundant captions and some component markings were omitted.
Use the V4.2 soldering guide for exact connections and capacitor polarities.

GERBERS
remi42C-B_Cu.gbr               Copper to KEEP. Clear the remaining stock.
remi42C-B_Engrave_text.gbr     Text to engrave after clearing copper.
remi42C-B_Engrave_logos.gbr    Wordmark and mascot to engrave separately.
remi-NPTH.drl                  Metric, 98 non-plated drills.
remi-Edge_Cuts.gbr             Outer edge and antenna window centre lines.
Files share conventional front-view PCB coordinates. For CAM transform ALL
layers together to copper-up once by X'=53-X, Y'=Y in mm before work offsets.
Engraving layers are filled cut regions. Never use them as copper or silk.
The NC files already include mirroring, tool offsets and translation.
The preview shows the copper-up result. Gold = copper, navy = cleared board,
cream = engraved text, turquoise = logos, white = holes. Colours are for review.

NC SIMULATION ASSUMPTIONS
GRBL-style metric absolute G54, spindle M3 S10000, USB edge away from operator.
Example single-sided blank 73 x 110 x 1.60 mm, nominal 0.035 mm copper.
G54 X0 Y0 at lower-left blank corner, Z0 on original copper surface.
Board lower-left X10 Y10, upper-right X63 Y100. Rapid Z +5.0 mm.
Maintain XY registration. Each cutter requires its own Z reference back to
the same top datum. No height map, clamp model, probing or tool changes.
The simulated paths extend beyond the finished outline and 0.15 mm below stock.

01     0.20 mm flat end mill, Z -0.065, 0.081 stepover, XY 100, plunge 35.
02/03  Separate optional engraving operations. Effective flat width 0.10 mm,
       final Z -0.120 from original surface (0.055 deeper than clearing).
       XY 100, plunge 30. A V-bit needs recalculation for tip, angle and depth.
04-07  Drills 0.8 / 1.0 / 1.2 / 2.2 mm. Counts 8 / 78 / 9 / 3. Z -1.75,
       plunge 70. Check actual drill point allowance and material thickness.
08     Antenna opening first, 1.0 mm centre-cutting end mill, through -1.75.
09-11  Same mill, outer profile to -1.20 then -1.50 and -1.75 with four
       nominal 3 x 0.4 mm holding tabs. XY 130 and plunge 40 in mm/min.
       The window slug and blank require independent support and retention.

CHECKS
Simulation re-read the numbered NC moves, swept nominal cutter widths, tested
the 98 drill positions and copper connectivity, and measured engraving distance
to remaining copper. See checks.txt. The 0.046 mm diagnostic is the distance
from an artwork clearance boundary to an existing trace, not a tool clearance.
The first Gerber digest belongs to the original 4.2 input. See SHA256SUMS
for this revision. Nominal results exclude runout, flex, machine errors and
copper burrs. Ground removal changes RF and return-path behaviour. No powered
test or physical fit check has been performed.

Before posting for a real machine, confirm the controller, spindle speed range,
material, actual cutters and runout, stock flatness, height compensation,
fixturing, safe travel, spoilboard and suitable dust extraction. Verify actual
controller limits and simulate on the intended sender. Check a scrap coupon
for isolation and legibility. Test continuity before connecting power.
