# Remi handheld · 4.2 and 4.2C

**Design review • Physical tests pending.** [Read the handbook](IMPLEMENTATION.md) · [Print the handbook](Remi-hardware.pdf) · [Rebuild the design](docs/REBUILD.md) · [Research register](docs/RESEARCH.md)

![Remi enclosure stack and exploded views](case/exploded.png)

## Select one fabrication route

| Route | Manufacturing files | Inspection |
|---|---|---|
| 4.2 with printed legends | [Factory ZIP](remi-v4.2-gerbers.zip) · [Individual layers](fab/) | [Board faces](board.png) · [Gerber report](verification.txt) |
| 4.2C with mechanical engraving | [CNC ZIP](Remi-4.2C-engraving-Gerbers.zip) · [Separate copper, text and logos](cnc/gerbers/) | [Copper-up preview](cnc/copper-up.png) · [Simulation log](cnc/checks.txt) |

**Keep both file sets separate.** 4.2C removes ground copper under the artwork. Its [GRBL example](Remi-4.2C-GRBL-simulation.zip) is for simulation only. Review [machine assumptions](cnc/README.txt) before preparing any toolpaths. Page 1 of the fit sheet is shared for mechanical registration. Its copper artwork is for factory geometry 4.2 only.

## Workshop documents

[Illustrated Egyptian parts list](egypt/Remi-EG.html) · [Printable list](egypt/Remi-EG.pdf) · [Bilingual CSV](egypt/Remi-EG.csv) · [Wiring booklet](remi-v4.2-assembly.pdf) · [1:1 fit sheet](print-1to1.pdf)

[Enclosure and fit](case/FIT.md) · [Six-part 3MF](case/remi.3mf) · [Editable SolidCraft assembly](case/project/main.asm.txt) · [First-article worksheet](docs/first-article.csv) · [Firmware test record](docs/checks/firmware.txt) · [Clean rebuild evidence](docs/checks/rebuild.txt)

![Signal and supply distribution](docs/system.svg)

## Print decision

**Print the paper template and fit blank first. Hold copper until the items below are checked.** V4.1 has reversed amplifier and charger assignments for the supplied product photos. Never mix the older copper, guide or front shell with this revision.

[Six-page soldering guide](remi-v4.2-assembly.pdf) · [Parts](components.csv) · [Pad-by-pad report](pin-audit.csv) · [Test run](verification.txt)

All orientations here look at the component face with USB up. Dimensions in mm. The supplied pictures are product listings, so test the actual units against page 1.

* **TP4056** 17.2 × 28. Left to right OUT−, B−, B+, OUT+. The dimension drawing gives 2.54 / 8.92 / 2.54 spacing. The component photo suggests wider outer spacings. Check actual holes and use individual insulated links by name if necessary. The separate PWR row reads GND, BAT−, BAT+, SW1. Its GND is a spare return. Do not connect B− directly to it.
* **MAX98357A** 18 × 19 nominal. Header on left, LRC, BCLK, DIN, GAIN, SD, GND, VIN downwards. GAIN and SD have isolated lands for the default breakout settings. Check SD bias on clones. Wire the speaker directly to its marked output holes. Omit the screw block. See the [reference PCB](https://github.com/adafruit/Adafruit-MAX98357-I2S-Amp-Breakout/blob/master/Adafruit%20MAX98357%20Breakout.brd) and [Adafruit pin functions](https://learn.adafruit.com/adafruit-max98357-i2s-class-d-mono-amp/pinouts).
* **HW-040** 25 × 18. The photo shows bent pins. Check the assumed 13 mm shaft-to-row distance and centred switch before changing to straight pins. Keep the shaft at (26.5, 12.5). If the row misses the template, stop and revise the footprint or independently secure and wire the module.
* **S3** 28 × 63.5 overall. Check 25.4 row spacing, USB reach and antenna overhang. First pin centres sit 3.08 below the carrier top. Four unplated clearance holes have no copper for GPIO14, GPIO46, GPIO3 and RST. Solder both supply pins and all grounds. The [project bench notes](../docs/s3-build.md) report only 0.4–1 V at the header on USB. Check independent 5 V input support and USB isolation before using a converter.
* **Display** 34 × 58, eight pins at the top, viewed from the lit face. Left to right LED, SCK, SDA, A0, RESET, CS, GND, VCC. Carrier order from top down is GND, LED, VCC, SCK, SDA, A0, RST, CS. Follow the crossover on page 3. Verify LED current limiting. Four SD pads stay open. Measure the rear socket and dry-fit the panel in the window.
* **Assembly access** 105 exposed rear lands, including 11 SMD lands and three test points. Of 33 wire holes, 32 are used with the shared LED return. Prewire the 15 holes under boards from the rear before installation, six CAM and four LIGHT under S3, three IN and two BOOST under CHG. Trim front tips to 0.2 maximum and insulate. Fit the battery barrier last after testing.

## Fit the V4.2 controls

**Use the V4.2 front shell and knob together.** The back, battery barrier and mounting posts retain the V3 geometry. The carrier is still 53 × 90 mm. The shell is still 58.6 × 125.7 mm in plan. Firmware and GPIO assignments are unchanged.

[Assembled controls](case/assembly.png) · [Non-electrical fit blank](case/fit-blank.stl) · [Front shell](case/shell.stl) · [Knob](case/knob.stl)

| Measurement | V3 | V4.2 |
|---|---|---|
| Microphone | 3V3 centre 1.26 mm under KY-040 | All six pad edges clear KY-040 by 5.60 mm |
| Pin arrangement | Vertical | Horizontal, 2.00 mm pitch for individual wires |
| Encoder axis above bottom edge | 14.0 mm | 12.5 mm |
| Gap under encoder PCB | 0.6 mm | 1.6 mm |
| Knob skirt above shell at rest | 0.4 mm | 1.5 mm |
| C1 centre from lower left | 44.25, 28 mm | 46.35, 28.6 mm |

1. Print the **fit blank** flat and at actual size. Use it only for alignment. Its holes are nominal sizes with no shrink compensation. Check printer accuracy before drawing conclusions from the fit. The separate 3MF contains the enclosure parts only.
2. On the unpowered assembly, use temporary 1.6 mm shims between KY-040 and carrier. Keep the boards parallel. Trim protruding solder and lugs under the module to 1.2 mm or less without damaging the joints. Check the actual encoder construction before trimming. Remove the shims after soldering.
3. Fit C1 with its marked negative lead at upper left and positive lead at lower right, viewed from the component side with USB up. The 3.5 mm lead pair is rotated.
4. Wire the microphone from left to right **3V3, GND, L/R, SCK, WS, SD** on the component side. The order reverses on the solder face. Run one wire for each pin, including separate GND and L/R leads. L/R connects to ground on the carrier, so no jumper at the microphone is needed. Use flexible insulated leads up to 0.85 mm outside diameter for the modeled path. Bend toward the knob and turn left in the strip above the encoder board. Keep the antenna window and microphone sound port clear. Match the breakout by pin name. The six modeled terminals use the YSF Lab two-row layout. Verify your breakout labels.
5. Check the shaft before cutting. The cap assumes a 6 mm D shaft protruding 6.1 mm above the bushing. Test full rotation and an unforced click. At the modeled 1 mm stroke, the shell and bushing both have 0.5 mm axial clearance. Verify the actual switch travel, print shrinkage and bore fit before relying on those gaps.

## Six-wire microphone

[Six leads and breakout](case/microphone.png) · [INMP441 datasheet, Table 6](https://www.makerhero.com/wp-content/uploads/2026/02/INMP441-Datasheet.pdf#page=8)

Looking at the component side with USB up, use these positions on the carrier. The cable row is 2 mm pitch. The microphone itself uses two rows of three pins in the model. Match by terminal label.

| Position | Carrier | INMP441 | Model colour | Connection |
|---|---|---|---|---|
| 1 | 3V3 | VDD | Red | 3.3 V |
| 2 | GND | GND | Black | Ground return |
| 3 | L/R | L/R | Purple | Channel select, grounded for left |
| 4 | SCK | SCK | Amber | GPIO4 |
| 5 | WS | WS | Blue | GPIO5 |
| 6 | SD | SD | Green | GPIO6 |

Before fitting the modules, verify continuity between L/R and GND and isolation from 3V3. The S3 firmware selects I2S_STD_SLOT_LEFT in voice.cpp. The sixth lead needs no new GPIO.

## Review basis

- [TI high-speed layout guidance](https://www.ti.com/lit/an/scaa082a/scaa082a.pdf) informed the shorter signal paths and clock return. This single-layer carrier cannot provide a continuous underlying reference plane. It makes no controlled-impedance claim.
- [Espressif antenna placement](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/pcb-layout-design.html) favours an antenna beyond the baseboard edge. The fixed case puts this module inside the outline. The window removes board material beneath most of the aerial. It cannot provide the recommended 15 mm clearance in every direction. Test Wi-Fi range with the back, battery and magnet installed.
- [MAX98357A supply bypass guidance](https://www.analog.com/media/en/technical-documentation/data-sheets/max98357a-max98357b.pdf#page=33) informed C2. This supplements the breakout’s local bypassing. Check components on the actual module.
- [PCBWay design guidance](https://www.pcbway.com/blog/Engineering_Technical/Tips_on_how_to_properly_design_layout_a_Printed_Circuit_Board_PCB.html) informed the labelled probe points. The points are exposed on the rear for assembly tests.

## Fabrication and verification

One bottom copper layer with solder mask and legends on both sides. No vias, jumpers or top copper. All 40 routed tracks are 0.45 mm wide, including power. The closest different-net track pair is 0.81 mm apart, above the requested 0.80 mm. Pads and pours use a separate 0.30 mm minimum. **This is unsuitable for a process requiring 0.80 mm between all copper features.** Confirm the fabricator accepts single-sided annular pads around unplated holes without stripping the copper.

Inspect both closed contours in the fabricator preview, including the internal antenna window. Confirm 98 unplated drills, a 0.25 mm minimum nominal annulus and 0.60 mm minimum copper-to-profile distance. Only upload the Gerber ZIP.

## Board and parts

53 × 90 mm, 1.6 mm FR4, one copper layer on the back, unplated holes, blue mask and white legends. Check the manufacturer's preview for the bottom copper and all four drill sizes. Solder on the copper side. Fit the small surface parts first, the S3 last.

| Location | Parts and connections |
|---|---|
| Controller | ESP32-S3 DevKitC-1 layout, N16R8, 2 × 22 pins. **25.4 mm row spacing only.** Do not use a 22.86 mm version. Both 3V3 pins must be soldered. |
| Screen | 1.8-inch ST7735S. GND, 3V3, LED to the LED pad, SCK to GPIO13, SDA to 12, A0 to 11, RESET to 10, CS to 9. The LED pad supplies 3V3. Check the module's backlight resistor. |
| Microphone | INMP441 SD to GPIO6, WS to 5, SCK to 4, plus 3V3 and GND. Run L/R to its own grounded pad. The row remains accessible after fitting the encoder. |
| Audio | MAX98357A DIN to GPIO16, BCLK to 15, LRC to 7, 3V3 and GND. Connect the 8 Ω speaker across the two amplifier outputs. |
| Encoder | KY-040 CLK to GPIO17, DT to 18, SW to 8, plus 3V3 and GND. |
| C1 | 470 µF, 6.3 V polymer, 8 × 8 mm. Match + to 3V3 and − to GND. |
| C2 | 100 nF X7R ceramic, 16 V, 1206. Fit on the copper face beside the amplifier header. |
| Scan lights | Q1 MMBT3904 SOT-23, single collector leg toward L−. R1 1 kΩ, R2 and R3 100 Ω each, all 1206. Two diffused white 3 mm LEDs, one anode each to L1 and L2, both cathodes to L−. |
| Camera | AI Thinker ESP32-CAM with OV2640. Fit a separate 220 µF, 10 V capacitor (6.3 × 11 mm) at the camera supply, negative stripe to GND. |

## Camera harness

Flash the camera on its USB base **before** wiring U0R. Remove the base and leave the microSD slot empty. Use seven short wires under 10 cm, with ground beside the clock. Pass them and the light leads through the barrier window. Route the cable left of the antenna when viewed from the front. On the solder side with USB up, the row reads **5V, 15, GND, 14, 2, U0R** from left to right.

| PCB marking | Camera pin | Function |
|---|---|---|
| 5V | 5V | Supply |
| GND | GND | Return |
| 15 | IO15 | Select to S3 GPIO41 |
| 14 | IO14 | Clock to S3 GPIO42 |
| 2 | IO2 | Picture data to S3 GPIO2 |
| U0R | U0R / RX0 | Requests from S3 GPIO1 |
| 13 near L− | IO13 | Scan light drive via R1, independent of the S3 screen clock |

The camera drives SPI mode 0 at 10 MHz. The S3 sends requests over a one-way 115200 baud UART. No MISO wire is needed. Disconnect the camera from the carrier before reprogramming it.

## Power and assembly

Use the protected TP4056 module with OUT−, BAT−, BAT+ and OUT+ in the matching positions. OUT− is board GND. Keep BAT− separate. Connect SW1 and SW2 to a latching switch rated for the measured load. The model assumes a 5.8 mm square body. The nominal cell envelope is 30 × 48 × 6 mm. Route the power leads through the [new barrier slots](case/FIT.md). Use the barrier in the 4.2 print set.

- Set the MT3608 output to 5.0 V on the bench before connecting its output. BOOST IN+ and IN− go to VIN+ and VIN−. BOOST 5V and GND go to VOUT+ and VOUT−.
- With power disconnected, check for shorts from 3V3 and 5V to ground. Verify the S3 accepts 5V at the header. Use one power source at a time. Disconnect the boost supply for USB programming.
- Test first with a current-limited bench supply. Verify rail stability during capture, Wi-Fi and sound before fitting the cell. Check the switch and converter ratings under load.
- Fit the battery last using a disconnected mating harness to BAT+ and BAT−. Verify polarity, cell protection and charger current against the actual cell specifications. Leave clearance around the pouch. Switch off to charge.

The solder-side test lands read 3V3, 5V and GND from top to bottom. Probe them before installing the barrier. On a bare board the display and audio 3V3 branches are separate. Confirm continuity between them once the S3 is soldered.

See the [assembly sequence](case/project/build_it.tab.txt) for the spacers, screws and fitting order. See [Espressif's board reference](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp-dev-kits-en-master-esp32s3.pdf#page=14) and the [Q1 pinout](https://www.onsemi.com/download/data-sheet/pdf/mmbt3904lt1-d.pdf#page=1).

## Firmware and bench test

From the repository root, substitute the camera USB port below.

```sh
arduino-cli compile --upload -p /dev/cu.usbserial-XXXX --fqbn esp32:esp32:esp32cam hardware/firmware/Remi_Cam_Wired
```

Follow the [handheld firmware instructions](IMPLEMENTATION.md#firmware-and-commissioning) with REMI_CAM_WIRED set to 1. For a screen mounted pins up, check orientation and set TFT_ROTATION to 2 if inverted.

1. Confirm the S3 logs “Wired camera found”. If absent, check U0R, common ground and the three SPI signals.
2. Open Scan and check the 160 × 120 preview. Take a photo and confirm both LEDs light during exposure, then turn off. Check the 1600 × 1200 JPEG and return to preview.
3. Repeat under load. If “Camera: packet lost” recurs, check supply voltage and wire lengths, then try 5 MHz in both cam_link.h copies and rebuild both boards.

## Reproduce

Use the [source map and rebuild procedure](docs/REBUILD.md). Check the [research register](docs/RESEARCH.md) when changing modules.
