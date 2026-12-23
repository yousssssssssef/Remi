# Remi v3 case fit

**Pass for the nominal closed model.** SolidCraft checked 33 bodies with `no_collisions(sweep: [])`. The check covers one closed pose. The CAD warnings concern separate pieces in the artwork, grouped components and three spacers.

The 53 × 90 × 1.6 mm board has 97 drills. The 62 rigid leads comprise 44 ESP32-S3, 7 amplifier, 5 encoder, 4 charger and 2 C1 pins. The remaining holes take 32 wires and 3 screws. The S3 requires 22 pins per row on a 2.54 mm pitch with 25.4 mm between rows. The antenna opening follows the board generator's rounded window.

## Assembly clearances

All distances are millimetres. The CAD gap estimates use nominal envelopes and exclude assembly tolerances.

| From | To | Gap |
|---|---|---:|
| 30 × 48 × 6 cell | Barrier | 0.80 |
| Cell | Back flat / closest rim | 0.90 / 0.64 |
| Cell | Booster / camera cable | 3.03 / 5.30 |
| Booster | Back / barrier | 0.60 / 1.30 |
| Camera bundle | Barrier / spacer | 0.40 / 1.51 |
| Barrier | S3 pin tails / light parts | 0.50 / 0.65 |
| Display | Amplifier / charger / S3 | 0.40 / 0.55 / 0.90 |

With USB at the top, PWR passes through the lower horizontal slot, IN through the vertical slot and BOOST through the short upper slot. The camera and light leads share the wide opening. The minimum distance from a drill edge to its opening is 0.70 mm across those 19 holes. Looking through the front, the camera bundle passes left of the antenna and inside the lower left screw post. The booster sits below the power slots at (42, 37.5) in PCB coordinates.

Have someone qualified check the design before use. Dry-fit actual modules, solder heights, plug, wires, adhesive, cell and printed parts before closing. The model approximates the camera harness and omits loose leads, connector, adhesive, screw heads and changes to cell thickness. Do not compress the cell to close the cover.

## Repeat the checks

From this directory, run `python3 check_fit.py`. After regenerating the PCB and updating the project SVGs, run `python3 check_fit.py --sync` to update the holes and window. Run `CAD=/path/to/cad ./export.sh` to check the closed model, measure gaps and recreate both PNGs and the print-only 3MF.
