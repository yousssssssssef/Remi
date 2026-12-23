# Research and design decisions

[Design index](../README.md) · [Implementation handbook](../IMPLEMENTATION.md) · [First-article worksheet](first-article.csv)

The register separates what the component manufacturer documents, what a product photo suggests and what this project has measured. The five photos below are supplied listing images. Pin order is read with the carrier component side up and USB away from the operator unless stated otherwise.

## Incoming inspection

| Reference photo | Working model | Acceptance check |
|---|---|---|
| [Dual-USB S3](references/s3.jpg) | 28 × 63.5 mm overall. First header centres 3.08 mm below carrier edge. | Confirm 22 per row, 2.54 mm pitch and 25.4 mm between rows. Try both USB cables. Inspect the antenna overhang. |
| [Charger](references/charger.jpg) | 17.2 × 28 mm protected board. OUT− / B− / B+ / OUT+ from left to right. | Drawing gives centres 0 / 2.54 / 11.46 / 14 mm. Photo suggests a different inner spacing. Measure. Never fit a reversed module. |
| [Mono amplifier](references/amp.jpg) | Approximately 18 × 19 mm, speaker to the right. | Check top-down LRC, BCLK, DIN, GAIN, SD, GND, VIN. Confirm default SD bias and direct speaker connections. |
| [HW-040](references/encoder.jpg) | 25 × 18 mm, right-angle pins supplied. | Measure shaft displacement and projected row location before replacing pins. Confirm CLK / DT / SW / + / GND from top down. |
| [Red V1.1 TFT](references/display.jpg) | 34 × 58 mm, 8 display pins and 4 unused SD pins. | Inspect backlight resistor, 3.3 V operation, ribbon clearance, card holder and pin order. Dry-fit before bonding acrylic. |

## Electrical decisions

| Reference | Application | Remaining uncertainty |
|---|---|---|
| [Espressif DevKitC-1 v1.1 pin tables](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) | Use the two 22-pin rows. Keep console, reserved and unrelated pins isolated. See the [controller definitions](../../firmware/Remi_Device/config.h). | The dual-USB clone may differ in header supply paths, LED pin or dimensions. |
| [Espressif PCB guidance](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/pcb-layout-design.html) | The internal opening removes FR4 beneath the antenna. The enclosed module cannot maintain a full 15 mm keepout on every side. | Compare RSSI, reconnects and audio dropouts with and without cell, back and magnet. |
| [Adafruit amplifier layout](https://github.com/adafruit/Adafruit-MAX98357-I2S-Amp-Breakout/blob/master/Adafruit%20MAX98357%20Breakout.brd) and [pin functions](https://learn.adafruit.com/adafruit-max98357-i2s-class-d-mono-amp/pinouts) | Check JP1 rotation and X1 polarity independently of the net list. On the pictured module 4.1 would put power on LRC. In 4.2 the top pin goes to IO7 and the bottom pin takes 3.3 V. Both speaker outputs are driven. | Check VIN, GND and mode bias on the actual breakout. No amplifier screw terminal in the case model. |
| [Analog Devices MAX98357 data sheet](https://www.analog.com/media/en/technical-documentation/data-sheets/max98357a-max98357b.pdf#page=33) | C2 is an additional 100 nF bypass at the supply header. C1 provides local bulk capacitance. | Confirm regulator transients during Wi-Fi and audio peaks. Check startup with the 470 µF load. |
| [INMP441 data sheet, pin functions](https://www.makerhero.com/wp-content/uploads/2026/02/INMP441-Datasheet.pdf#page=8) | Grounded L/R selects the left slot used by [voice.cpp](../../firmware/Remi_Device/voice.cpp). Separating L/R and GND leads avoids a hidden jumper. | Breakout layout and microphone aperture vary. Test speech with the finished front and speaker active. |
| [AI Thinker camera reference](https://aggregate.ee.engr.uky.edu/DIT/ESP32CAM/esp32cam20210317.pdf#page=16) and [wired camera firmware](../../firmware/Remi_Cam_Wired/Remi_Cam_Wired.ino) | Repurpose SD pins, reserve RX0 for requests, and use IO13 for scan light control. The [packet definition](../../firmware/Remi_Cam_Wired/cam_link.h) is shared with the S3. | Confirm boot strapping on actual modules. Keep SD empty and disconnect U0R for upload. |
| [onsemi MMBT3904 pin diagram](https://www.onsemi.com/download/data-sheet/pdf/mmbt3904lt1-d.pdf#page=1) | Q1 pin 1 base via 1 kΩ, 2 emitter to GND, 3 collector to common LED cathodes. R2 and R3 are independent 100 Ω current limiters. | Estimate each current with (5 V − LED Vf − transistor drop) / 100 Ω. Measure actual current and light pulse timing. |
| [TP4056 module notes](https://make.epfl.ch/storage/media/1242/Module_charge_TP4056.pdf#page=5) and [Adafruit LiPo protection guidance](https://learn.adafruit.com/li-ion-and-lipoly-batteries/protection-circuitry) | Keep battery terminals separate from protected load outputs. Switch the load off for charging. Avoid simultaneous boost and S3 USB supplies. | Confirm actual cell chemistry, polarity, protection, charge setpoint, charge current and temperature. Charger listings do not specify a safe current for a particular cell. |
| [TI layout guidance](https://www.ti.com/lit/an/scaa082a/scaa082a.pdf) | Shortened camera routing in 3.0 and paired clock with ground in the harness. A single face precludes a continuous underlying reference plane. | No impedance guarantee. Milling clearance pockets reduces ground area. Compare both variants under sustained capture. |

## Procurement in Egypt

Use [the bilingual checklist](../egypt/Remi-EG.html) offline. The shop links are examples of terms, package types and listing photographs. Confirm stock, dimensions and rating before buying. There is no order or quoted total.

- [RAM 1206 resistors](https://www.ram-e-shop.com/shop/smd-resistor-0-25w-size-1206-price-per-1-resistor-8886), [UGE 100 nF X7R](https://uge-one.com/product/smd-chip-capacitor-size-1206-3216-metric-100nf-%C2%B110-50v-x7r/), [Makers MMBT3904](https://makerselectronics.com/product/mmbt3904-1am-40v-200mw-10010ma1v-200ma-npn-sot-23-smd-transistors/) and [Makers 220 µF](https://makerselectronics.com/product/capacitor-220uf-10v/) cover the surface parts and camera capacitor. Verify the body height on C2 and C3.
- **C1 needs a short radial body.** The [8 × 8 mm example](https://www.micros.com.pl/en/product/kk-4700608x8%2C51156.html) illustrates the target size. Confirm 3.5 mm lead pitch. The [Panasonic 6SEP470M](https://industrial.panasonic.com/ww/products/pt/OS-CON/models/6SEP470M) matches voltage, capacitance and pitch but its 12 mm body exceeds the modeled height.
- [Future Electronics Egypt INMP441](https://store.fut-electronics.com/products/inmp441-mems-microphone-i2s), [RAM OV2640 board](https://www.ram-e-shop.com/shop/kit-esp32-camera-ov2640-esp32-cam-development-board-with-camera-ov2640-7995), [RAM boost converter](https://www.ram-e-shop.com/shop/dc-dc-206-dc-dc-step-up-voltage-converter-adjustable-2a-mt3608-2-24vdc-to-5-28vdc-sku-dc206-8847) and [Ekostra protected charger](https://ekostra.com/ar/product/tp4056-5v-1a-18650-battery-charger-module-with-protection-type-c-usb) illustrate common module names. Verify the output and actual board size.
- The guide uses C3 and Q1 photographs from Makers, camera and converter photographs from RAM and the microphone photograph from Future Electronics Egypt. The five listing images above came from the builder. Product images remain attributable to their owners. Review redistribution rights before publishing externally. Other illustrations are generated in [make.py](../egypt/make.py).

## Evidence and documentation method

[OSHWA documentation guidance](https://certification.oshwa.org/process/documentation.html) informed the separation of editable design inputs, manufacturing outputs, BOM and assembly instructions. [Raspberry Pi’s Pico documentation](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html) and [Arduino’s Portenta Breakout resources](https://docs.arduino.cc/hardware/portenta-breakout) informed the drawing, pinout and file index. No certification, production approval or licence grant is implied.

The carrier is generated with Python. The [routing source](../routing.py), [bare-board groups](../verify_fab.py) and [pad inventory](../pin-audit.csv) describe electrical connectivity. The [system drawing](system.svg) is functional. There is no separate editable KiCad schematic or STEP export in this revision. Edit the [SolidCraft source](../case/project/main.asm.txt) for the enclosure.

## Earlier shopping lists

Some earlier notes described an 8.5 mm switch, a large IRLZ44N, a 100 kΩ resistor and a smaller window. These do not match the 4.2 assembly. Use the modeled 5.8 mm latching switch after confirming its DC current rating, the SOT-23 MMBT3904 with 1 kΩ base resistor, two 100 Ω LED resistors and the 43 × 59 × 1.2 mm cover. The camera has its own 32 × 8.8 mm window. If the small switch cannot handle measured inrush and running current, revise the power circuit before assembly.
