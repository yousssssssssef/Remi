# Remi V4.2 case fit

**Pass for the nominal closed model.** SolidCraft checked 39 bodies with `no_collisions(sweep: [])`. A separate copy also passed at a simulated 1.0 mm press with the shaft and cap lowered together. The bushing stays fixed. Contact between the shaft end and the cap is intentional. These are endpoint checks. The CAD warnings concern separate pieces in the artwork, grouped components and three spacers.

The 53 × 90 × 1.6 mm board has 98 drills. The 62 rigid leads comprise 44 ESP32-S3, 7 amplifier, 5 encoder, 4 charger and 2 C1 pins. The remaining holes take 33 wires and 3 screws. The S3 requires 22 pins per row on a 2.54 mm pitch with 25.4 mm between rows. The antenna opening follows the board generator's rounded window.

The V4.2 shell measures 58.6 × 125.7 × 26.9 and is 2.5 deeper than V4.1. This leaves space for the 34 × 58 display, a 20 × 30 × 3 nominal rear SD socket and short 0.35 solder tails. The display connector is at the USB end. Omit the amplifier screw terminal. The model uses the Adafruit reference outline, a 13 mm assumed encoder offset, 6.1 mm of shaft above the bushing, 0.6 S3, 1.4 charger, 1.6 encoder and 2.2 amplifier standoffs. Verify all of these with the real assembly before cutting pins or shafts. The charger picture and drawing differ in apparent pad spacing.

## Assembly clearances

All distances are millimetres. The CAD gap estimates use nominal envelopes and exclude assembly tolerances.

| From | To | Gap |
|---|---|---:|
| 30 × 48 × 6 cell | Barrier | 0.80 |
| Cell | Back flat / closest rim | 0.90 / 0.64 |
| Microphone pad edge | Encoder PCB | 5.60 |
| Nearest microphone lead | Encoder PCB | 1.53 |
| Nearest microphone lead | C1 / S3 | 1.31 / 1.26 |
| C1 | Encoder PCB / amp / display | 4.45 / 1.29 / 0.90 |
| Knob skirt | Face at rest / 1 mm press | 1.50 / 0.50 |
| Encoder assembly | Shell at bore | 0.36 |
| Trimmed encoder joints | Carrier with 1.6 mm standoff | 0.40 |
| Cell | Booster / camera cable | 3.03 / 5.30 |
| Booster | Back / barrier | 0.60 / 1.30 |
| Camera bundle | Barrier / spacer | 0.40 / 1.51 |
| Barrier | S3 pin tails / light parts | 0.50 / 0.65 |
| Display | Amplifier / charger / S3 | 2.70 / 2.00 / 0.89 |

With USB at the top, PWR passes through the lower horizontal slot, IN through the vertical slot and BOOST through the short upper slot. The camera and light leads share the wide opening. The minimum distance from a drill edge to its opening is 0.70 mm across those 19 holes. Looking through the front, the camera bundle passes left of the antenna and inside the lower left screw post. The booster sits below the power slots at (42, 37.5) in PCB coordinates.

Have someone qualified check the design before use. Dry-fit actual modules, solder heights, plug, wires, adhesive, cell and printed parts before closing. The model approximates the camera bundle and six microphone wires. It omits other loose leads, connector bodies, adhesive, screw heads and changes to cell thickness. Do not compress the cell to close the cover.

The minimum component-side gap between the edge of a microphone pad and any adjacent module is 0.83 mm. Each hole accepts a straight 3 mm diameter access envelope in the nominal model, tested one at a time. This measurement covers vertical insertion and excludes the iron, insulation flare and breakout-specific connections. The solder face is accessible before the barrier goes on.

The dial axis is (26.5, 12.5) mm from the lower left of the carrier with USB up. The shell has a 7.8 mm opening, an internal 15 × 16 mm recess and 2 mm of face thickness above the recess. Minimum CAD wall checks measured 1.249 mm on the shell and 1.6 mm on the cap. Actual printed thickness can vary.

## Repeat the checks

From this directory, run `python3 check_fit.py`. After regenerating the PCB and updating the project SVGs, run `python3 check_fit.py --sync` to update the holes and window. Run `CAD=/path/to/cad ./export.sh` to check the closed model, measure gaps and recreate the assembly views, individual STLs and enclosure 3MF. This also runs the pressed model and print mesh checks.
