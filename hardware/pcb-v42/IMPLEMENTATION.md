# Remi hardware implementation

**Engineering prototype · Carrier 4.2 / 4.2C · Enclosure 4.2 · 23 December 2026**

![SolidCraft render of the closed Remi handheld, rear and side views](case/closed.png)

Remi puts a display, push encoder, microphone, speaker and camera in a handheld enclosure. The ESP32-S3 handles the interface and audio. A second ESP32 captures images. A 53 × 90 mm carrier connects the modules on a single copper face.

## What you can build from this package

| If you need to… | Start with |
|---|---|
| Buy parts in Egypt | [Illustrated bilingual list](egypt/Remi-EG.pdf) and [28-line BOM](components.csv) |
| Check the actual modules | [True-size A4 sheet](print-1to1.pdf) and [fit blank](case/fit-blank.stl) |
| Choose a fabrication method | Pages 3–4 and the [design index](README.md) |
| Assemble and wire one unit | [Soldering and wiring booklet](remi-v4.2-assembly.pdf) and [pad inventory](pin-audit.csv) |
| Change or print the housing | [Editable project](case/project/) and [six-part 3MF](case/remi.3mf) |
| Commission the device | Pages 7–8 and the [first-article record](docs/first-article.csv) |

> **Hold fabrication until the actual modules fit.** The design passed digital checks. The supplied photos are product references, and these are CAD renders. The assembled 4.2 device, battery system and CNC process still need physical tests. Retire 4.1 for this module set.

---

# Electrical architecture

![Signal groups and protected battery path](docs/system.svg)

## Follow the power from the cell

The 1S pouch connects to B+ and B−. Protected OUT+ feeds SW1, then a latching switch returns to SW2. The carrier connects SW2 to converter IN+. OUT− is the common return. Keep B− separate from board GND. Set the MT3608 to 5.0 V with its output disconnected before attaching the load.

| Rail | Loads and return | Check before enabling |
|---|---|---|
| Protected cell | Switch and boost input | Cell polarity, allowable charge and discharge current, switch rating |
| Boost 5 V | S3 header, camera and two LED resistors | Confirm the actual S3 accepts external input and isolate USB |
| Display 3.3 V | ST7735S logic and LED | Check backlight current limiting and available regulator current |
| Audio 3.3 V | MAX98357A VIN, INMP441, HW-040 | Fit C1 and C2. Check dips with Wi-Fi and audio active |

The display and audio 3.3 V branches meet **inside the S3**. They should be separate on the bare board. Solder both header pins. Earlier USB testing measured only 0.4–1 V on the S3 5 V header, so a working USB screen does not validate camera power.

## Two processors, two buses

The S3 requests frames over TX GPIO1 to camera RX0 at 115200 baud. The camera clocks frames back as SPI master in mode 0 at 10 MHz. Its IO15, IO14 and IO2 go to S3 GPIO41, GPIO42 and GPIO2. The camera’s IO13 drives the scan lights through R1 and Q1. Leave microSD empty.

---

# Factory carrier 4.2

![Component face on the left and solder face on the right, USB edge up](board.png)

**Left** shows the component face. **Right** shows the solder face. Flip left to right with USB at the top. The [coordinate list](pin-audit.csv) uses millimetres from the lower-left corner of the component face.

| Manufacturing requirement | Nominal or observed value |
|---|---|
| Finished board | 53 × 90 × 1.6 mm FR4, bottom copper only |
| Tooling | 98 unplated drills. 8 × 0.8, 78 × 1.0, 9 × 1.2 and 3 × 2.2 mm |
| Copper | 40 routed paths, 0.45 mm width, 0.810 mm minimum different-net track gap |
| Other clearances | 0.300 mm minimum copper gap, 0.250 mm minimum nominal ring, 0.600 mm to profile |
| Profile | Rounded exterior and 18.3 × 6.7 mm antenna opening with R1.2 corners |
| Finishes | Both masks and both printed legends. Confirm foil weight and finish with the board house. |

## Factory handoff

Use [remi-v4.2-gerbers.zip](remi-v4.2-gerbers.zip) unchanged. Review both contours and drill registration. Confirm the shop retains copper annuli around unplated holes. A process requiring 0.8 mm around every copper feature will not work. Verify the returned preview against this drawing.

The 105 exposed rear lands comprise 91 drilled lands, 11 SMD lands and three test points. Four S3 positions and three screws account for the remaining seven holes. See the [fabrication verification](verification.txt) for the archived checks.

---

# CNC carrier 4.2C

<div class="split"><img src="cnc/copper-up.png" alt="Simulated copper up engraving and cutout"><div>
<h2>One setup, copper facing up</h2>
<p>Use the 4.2C copper and artwork together. The wordmark, mascot and compact pin key occupy openings in the ground pour. Engraving the same design on factory 4.2 would cut copper.</p>
<p><strong>Gold</strong> shows copper. Navy shows cleared stock. Cream shows text and turquoise shows the two logos. White areas are through cuts.</p>
<h2>Registration</h2>
<p>The Gerbers use front coordinates. For bottom-side CAM, transform all layers together once with X′ = 53 − X and Y′ = Y. The NC previews already include that flip and an offset of +10 mm on both axes.</p>
<p>The sample G54 origin is the lower left of a 73 × 110 mm blank, with Z zero on the original copper surface. The USB edge is farthest from the operator.</p>
<h2>Simulation only</h2>
<p>The programs contain real motion and spindle commands. The machine, controller, fixture, cutter dimensions, runout, surface map and feeds are unconfirmed. Regenerate for the machine and measure a test coupon first.</p>
</div></div>

| Order | Operation | Simulated tool |
|---|---|---|
| 01 | Clear unwanted copper | 0.20 mm flat cutter |
| 02 / 03 | Optional text, then logos | Separate 0.10 mm effective cuts |
| 04–07 | Drill by diameter | 0.8 / 1.0 / 1.2 / 2.2 mm |
| 08–11 | Window, profile and four retaining tabs | 1 mm centre-cutting end mill |

The [simulation record](cnc/checks.txt) shows 48 connected regions and zero stray islands. The swept minimum distance to remaining copper was 0.448 mm for text and 0.450 mm for logos, rounded down. The ground pour lost about 735 mm². Test RF range and supply stability separately on this variant.

[Engraving Gerbers](Remi-4.2C-engraving-Gerbers.zip) · [Setup assumptions](cnc/README.txt) · [GRBL simulation](Remi-4.2C-GRBL-simulation.zip)

---

# Fit and enclosure

![Exploded SolidCraft views of the housing and internal stack](case/exploded.png)

## Measure before cutting any leads

Print page 1 of the separate fit sheet at 100%. Check its 100 mm bar. Use the nonconductive blank to test pin registration, screw posts and connector access. Record measured values in the first-article sheet. This handbook is not to scale.

| Item | Fit criterion |
|---|---|
| S3 | Two rows of 22, pitch 2.54 mm, 25.4 mm apart. Both plugs must seat fully. |
| Charger | USB up. OUT−, B−, B+, OUT+. Nominal intervals 2.54 / 8.92 / 2.54 mm. Check the actual board. |
| Encoder | Shaft centre (26.5, 12.5) mm. Verify assumed 13 mm offset and 6.1 mm shaft above bushing. |
| TFT | 34 × 58 mm. Check rear SD holder, wire tails and lit area with the window in place. |
| Amplifier | Header on left. LRC nearest USB, VIN nearest C1. Omit the terminal block. |
| Cell | 30 × 48 × 6 mm nominal. Reject pressure on the pouch, connector or leads. |

The 4.2 front shell measures 58.6 × 125.7 × 26.9 mm. Its extra 2.5 mm depth accommodates the display socket. The closest modeled display-to-S3 gap is 0.89 mm. The knob clears the face by 1.50 mm at rest and 0.50 mm at a simulated 1 mm press.

The model omits some wiring, adhesive, screw heads and connector bodies. Check actual clearances with the shell open, then bring the back into place without force. See the [fit report](case/FIT.md) for the measurement limits.

---

# Assembly order

<div class="pair"><img src="case/assembly.png" alt="Module seating"><img src="case/microphone.png" alt="Separate microphone leads"></div>

1. **Program the camera while disconnected.** Keep the battery and USB supplies off during assembly. Check the board orientation, all holes and the antenna opening. Inspect the copper after milling.
2. **Populate the rear SMD parts.** R1 is 1 kΩ. R2 and R3 are 100 Ω each. C2 is 100 nF X7R. Orient the single Q1 collector leg toward L−. Leave all three test points accessible.
3. **Prewire 15 hidden holes.** Feed six CAM and four LIGHT leads from the rear under the S3, then three IN and two BOOST leads under the charger. Trim the front tips to 0.2 mm or less and insulate them. Keep the PWR GND spare free.
4. **Fit the front modules.** Use temporary shims of 2.2 mm for the amplifier, 1.6 for the encoder, 1.4 for the charger and 0.6 for the S3. Wire the speaker to OUT+ and OUT− only. Fit C1 stripe upper left, positive lower right on the component face. Seat the S3 last. Leave GPIO14, GPIO46, GPIO3 and RST clearance holes unsoldered.
5. **Wire the display by signal name.** Facing the illuminated panel with its header up, read LED, SCK, SDA, A0, RESET, CS, GND, VCC. The carrier runs GND, LED, VCC, SCK, SDA, A0, RST, CS downwards. Use flexible wires. Insulate the tails above USB.
6. **Connect all six microphone leads.** The component face reads 3V3, GND, L/R, SCK, WS, SD from left to right. L/R has its own grounded pad. Use insulation up to 0.85 mm OD. Route above the knob and clear the acoustic port.
7. **Finish the camera harness.** Keep it under 100 mm with GND beside clock. Fit C3 across camera power, stripe to ground. Connect separate anodes to L1 and L2. Insulate a shared cathode splice to L−. Connect camera IO13 to the separate 13 pad.
8. **Test before closing.** Fit the barrier after checking the rear joints. Route each bundle through its own slot. Use two M2 × 8 screws for the board, two more for the back and one M2 × 20 countersunk upper screw. Fit the battery last.

See [six-page wiring guide](remi-v4.2-assembly.pdf) for the individual wires and every S3 position.

---

# Firmware and commissioning

## Build the paired sketches

Build from the repository root. The validated toolchain used Arduino CLI 1.6.0 and Espressif core 3.3.13. The installed libraries included ArduinoJson 7.4.3, WebSockets 2.7.2, Adafruit GFX 1.13.0, BusIO 1.17.4 and ST7735/ST7789 1.12.0. Use the example configuration in a clean copy. Keep local credentials private.

```sh
cd hardware/firmware
test -f Remi_Device/secrets.h || cp Remi_Device/secrets.example.h Remi_Device/secrets.h
cmp Remi_Device/cam_link.h Remi_Cam_Wired/cam_link.h
arduino-cli compile --fqbn esp32:esp32:esp32cam Remi_Cam_Wired
S3='esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=esp_sr_16,PSRAM=opi'
arduino-cli compile --fqbn "$S3" Remi_Device
```

Identify each port with `arduino-cli board list`. For a deliberate upload, add `--upload -p PORT` to the corresponding compile command, substituting the actual port. Disconnect boost output before S3 USB use. Disconnect the camera harness for programming because RX0 also carries requests. Select the wired sketch and keep `REMI_CAM_WIRED` at 1.

## First power

| Stage | What to do | Stop if |
|---|---|---|
| Cold board | Check bare continuity groups and adjacent pads. Test polarity with the cell unplugged. | Shorts, lifted rings, reversed connector or B− bridged to GND |
| S3 alone | Check USB boot, knob, display and audio. Test TFT rotation 2 only if inverted. | Heating, resets or excessive current |
| Bench power | Establish S3 header input support. Use one current-limited supply with USB disconnected. | Rail outside part limits or unstable voltage |
| Full load | Record 5 V and both 3.3 V branches during Wi-Fi, sound and capture. | Repeated resets, excessive heat or lost frames |
| Battery | Verify cell ratings, charge current, switch and converter capacity. Switch off for charging. | Unexpected current, temperature or pouch pressure |

Prior breadboard results do not establish a safe current limit for the finished unit. Document the actual parts, equipment settings and measurements before acceptance.

---

# Verification and fault isolation

## What has passed

| Check | Recorded result | Evidence |
|---|---|---|
| Factory export | 105 exposed lands, 98 drills, 48 copper regions | [Fabrication log](verification.txt) |
| CNC preview | 48 regions, no isolated remnants, 98 drills | [Cut simulation](cnc/checks.txt) |
| Enclosure | 39 modeled bodies, closed and pressed endpoints, six 3MF items | [Fit report](case/FIT.md) |
| Sketch builds | S3 2,807,829 program bytes, camera 1,024,998 bytes | [Compiler and host results](docs/checks/firmware.txt) |
| Desktop tests | Voice, game, camera protocol and interface passed | [Host suite](../test/run.sh) |
| Companion checks | Eight passed for setup time zones and earlier breadboard wiring | [Node results](docs/checks/node.txt) |

## What remains open

Log one record per physical unit and PCB variant. Include photos of both faces, the assembled stack, meter readings and serial output. No completed 4.2 bench record exists yet. Older breadboard results have a different power path.

| Symptom | First distinction to make |
|---|---|
| Screen works but camera is absent | Check camera 5 V at the module. USB alone may leave the header unpowered. Then check common GND, RX0, select and clock. |
| Camera drops packets | Inspect cable length, GND beside clock and rail droop. If needed, lower CAM_SPI_HZ to 5 MHz in both headers and rebuild both devices. |
| Silent microphone | Check 3.3 V, L/R continuity to GND and left-slot selection. Verify the case port is open. |
| Audio clicks or cuts out | Check VIN at the amplifier, SD bias and supply dips. Inspect both speaker wires for shorts to GND. |
| LEDs dark or always on | Check camera IO13, Q1 pin orientation, common cathodes and both 100 Ω branches. |
| Dial binds, back bows or USB will not seat | Remove power. Recheck standoffs, shaft height, solder tails, wire routing and plug overhang. |

Pass the camera test only after the log reports **Wired camera found**, 160 × 120 preview works, both lights pulse, a 1600 × 1200 JPEG is received and preview resumes. Repeat in the closed enclosure with Wi-Fi and audio active.

---

# Design history and research

| Revision | Decision and evidence |
|---|---|
| Bench prototypes | The earlier analog microphone experiment produced mostly zero samples. Digital INMP441 recording worked on the ESP32-CAM bench. The later S3 breadboard used separate microphone and amplifier buses. |
| 2.1 → 3.0 | Replaced dual header widths with a 25.4 mm pattern, connected all J3 grounds and shortened the four camera signals from 68.30 to 51.24 mm in 3.0. |
| 4.0 → 4.1 | Lowered the dial axis, moved the microphone row beyond the encoder and provided a sixth lead for L/R. The old orientation of the amplifier and charger is unsafe for these modules. |
| 4.2 | Corrected both header orders. Added GAIN and SD isolated pads. Adjusted the S3 rows, C2, encoder, display model and shell depth. Enlarged the ground return near a mounting screw. |
| 4.2C | Retained pin locations and routing. Reserved ground-free areas for mechanical engraving. Separate text and logo paths allow either operation to be skipped. |

## How to review a substitution

<div class="photos"><img src="docs/references/s3.jpg" alt="S3"><img src="docs/references/charger.jpg" alt="TP4056"><img src="docs/references/amp.jpg" alt="MAX98357A"><img src="docs/references/encoder.jpg" alt="HW-040"><img src="docs/references/display.jpg" alt="Display"></div>

These five supplier pictures were supplied by the builder. Check the delivered modules against the reference images, pin order and dimensions. The charger photograph and its dimension drawing disagree on apparent spacing. Exact fit requires a measured sample.

The [research register](docs/RESEARCH.md) links the controller, amplifier, microphone, camera, driver and power references. The [earlier bench log](../docs/bench-log.md) documents the microphone experiment. Keep bench wiring separate from the handheld pin map.

## Changes and sign-off

Record the PCB variant, module IDs, toolchain and source hashes with every test. Regenerate the affected fabrication outputs after a source change. Repeat the independent connectivity, fit and firmware checks. Never promote a simulation result to a physical pass. Use [first-article.csv](docs/first-article.csv) to record evidence, owner and disposition.
