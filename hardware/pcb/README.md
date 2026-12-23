# Remi handheld · SPI camera carrier

[Board preview](board.png) · [1:1 fit sheet](print-1to1.pdf) · [Gerbers and drill file](remi-board-gerbers.zip) · [Exploded view](case/exploded.png) · [Printable parts](case/remi.3mf) · [Editable case](case/project/)

**Prototype.** Before ordering, print at 100%, measure the 100 mm reference and lay the actual modules on the sheet. Check both S3 header positions, USB openings, charger pad order, encoder height and cable clearance. The model uses nominal module sizes and represents the camera harness as a strip. Physical fit, battery operation and camera speed still need bench tests.

## Board and parts

Revision 2.1 uses **0.45 mm tracks** on all nets, including power, with a minimum **0.80 mm edge-to-edge gap between routed tracks on different nets**. The measured minimum is 0.81 mm. Pads and the ground plane use a separate 0.30 mm minimum copper clearance. The closest copper gap is 0.305 mm. A fabrication process requiring 0.80 mm everywhere cannot use this layout.

Power traces are narrower than on v2. Verify voltage drop and temperature at peak load with the intended copper weight before battery operation.

53 × 90 mm, 1.6 mm FR4, one copper layer on the back, unplated holes, blue mask and white legends. Check the manufacturer's preview for the bottom copper and all four drill sizes. Solder on the copper side. Fit the small surface parts first, the S3 last.

| Location | Parts and connections |
|---|---|
| Controller | ESP32-S3 DevKitC-1 layout, N16R8, 2 × 22 pins. Use the matching second row for 22.86 or 25.4 mm spacing. Both 3V3 pins must be soldered. |
| Screen | 1.8-inch ST7735S. GND, 3V3, LED to the LED pad, SCK to GPIO13, SDA to 12, A0 to 11, RESET to 10, CS to 9. The LED pad supplies 3V3. Check the module's backlight resistor. |
| Microphone | INMP441 SD to GPIO6, WS to 5, SCK to 4, plus 3V3 and GND. Tie L/R to GND at the mic. Wire 3V3 before fitting the encoder. |
| Audio | MAX98357A DIN to GPIO16, BCLK to 15, LRC to 7, 3V3 and GND. Connect the 8 Ω speaker across the two amplifier outputs. |
| Encoder | KY-040 CLK to GPIO17, DT to 18, SW to 8, plus 3V3 and GND. |
| C1 | 470 µF, 6.3 V polymer, 8 × 8 mm. Match + to 3V3 and − to GND. |
| Scan lights | Q1 MMBT3904 SOT-23, single collector leg toward L−. R1 1 kΩ, R2 and R3 100 Ω each, all 1206. Two diffused white 3 mm LEDs, one anode each to L1 and L2, both cathodes to L−. |
| Camera | AI Thinker ESP32-CAM with OV2640. Fit a separate 220 µF, 10 V capacitor (6.3 × 11 mm) at the camera supply, negative stripe to GND. |

## Camera harness

Flash the camera on its USB base **before** wiring U0R. Remove the base and leave the microSD slot empty. Use seven short wires under 10 cm, with ground beside the clock. Pass them and the light leads through the barrier window.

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

Use the protected TP4056 module with OUT+, BAT+, BAT− and OUT− in the matching positions. OUT− is board GND. Keep BAT− separate. Connect SW1 and SW2 to a latching switch rated for the measured load. The model assumes a 5.8 mm square body. Route the power leads through the barrier slots.

- Set the MT3608 output to 5.0 V on the bench before connecting its output. BOOST IN+ and IN− go to VIN+ and VIN−. BOOST 5V and GND go to VOUT+ and VOUT−.
- With power disconnected, check for shorts from 3V3 and 5V to ground. Verify the S3 accepts 5V at the header. Use one power source at a time. Disconnect the boost supply for USB programming.
- Test first with a current-limited bench supply. Verify rail stability during capture, Wi-Fi and sound before fitting the cell. Check the switch and converter ratings under load.
- Fit the battery last using a disconnected mating harness to BAT+ and BAT−. Verify polarity, cell protection and charger current against the actual cell specifications. Leave clearance around the pouch. Switch off to charge.

See the [assembly sequence](case/project/build_it.tab.txt) for the spacers, screws and fitting order. See [Espressif's board reference](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp-dev-kits-en-master-esp32s3.pdf#page=14) and the [Q1 pinout](https://www.onsemi.com/download/data-sheet/pdf/mmbt3904lt1-d.pdf#page=1).

## Firmware and bench test

From the repository root, substitute the camera USB port below.

```sh
arduino-cli compile --upload -p /dev/cu.usbserial-XXXX --fqbn esp32:esp32:esp32cam hardware/firmware/Remi_Cam_Wired
```

Follow the [S3 setup and upload guide](../docs/s3-build.md) with REMI_CAM_WIRED set to 1. For a screen mounted pins up, check orientation and set TFT_ROTATION to 2 if inverted.

1. Confirm the S3 logs “Wired camera found”. If absent, check U0R, common ground and the three SPI signals.
2. Open Scan and check the 160 × 120 preview. Take a photo and confirm both LEDs light during exposure, then turn off. Check the 1600 × 1200 JPEG and return to preview.
3. Repeat under load. If “Camera: packet lost” recurs, check supply voltage and wire lengths, then try 5 MHz in both cam_link.h copies and rebuild both boards.

## Rebuild

Run `uv run build_board.py` here and `zsh test/run.sh` from hardware. The PCB generator checks track width, track spacing, overall copper clearance, connectivity and S3 pins, then copies the artwork into the case project. After board edits, verify the case drill pattern and artwork again before printing. The 3MF contains printed parts only.
