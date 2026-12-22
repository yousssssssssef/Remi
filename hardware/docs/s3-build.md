# Build Remi 2.0 with the ESP32-S3

Screen, knob, speaker and microphone around **one small breadboard**, powered over USB. The battery and the wireless camera come later (sections 7 and 8). The 3D version of this page, with every wire and the real screen running, is the **ESP32-S3** view of the [simulator](../sim/README.md) (`#s3`). To change the wiring yourself, open [`remi-2.0.ysflab`](../remi-2.0.ysflab) in [YSF Lab](https://github.com/yousssssssssef/ysf-lab).

**Status:** the firmware compiles and the voice parts pass their computer-side tests. On 22 December 2026 it was flashed onto the S3 through the UART port, started, and took the serial test keys. The builder then wired it with the amplifier on 3.3 V and reports that it works. Talking to Remi through Gemini has not been recorded as tested.

## 1. Before you wire

1. **Solder** the header pins on the amplifier and microphone, and the speaker wires if they are loose.
2. **Unplug USB** whenever you change a wire.
3. **You don't need the 5V pin.** On the board this was built with, it gets no power from USB (it read 0.4–1 V on both ports), so the amplifier runs from 3.3 V. That is quieter, but needs no soldering.
   - Many S3 boards have an open "IN-OUT" pad pair on the back that causes this. Joining the pads with solder should give the pin 5 V. Before soldering, check that one pad reads about 5 V and the other about 0 V. Afterwards, never power the 5V pin from another supply while USB is connected.
4. **Check the labels.** Boards from different makers can order their pins differently. If a label on your part disagrees with a hole below, follow the label.

## 2. Why one breadboard is enough

The S3 is so wide that it covers almost every hole beside its own pins. Pushed to one side, it leaves one free hole per pin on the other side. The S3's left header has enough usable pins for every part, so the firmware uses only that side.

The breadboard holds the S3 and shares out 3.3 V and GND. The other parts sit on the table around it, each on its own jumper wires.

**You need:** 2 male–male wires, 24 male–female wires, and the 2 speaker wires. If you run short of male–female, push a male–male wire into a female–female one.

**Seat the S3**

1. Put the breadboard with row 1 away from you and column a on your left.
2. Hold the S3 with its antenna at row 1 and its USB ports toward you.
3. Put its right pins in **column j** and its left pins in **column b**, rows 1–22. A narrower S3 lands in column c instead; that works too.
4. Check that all of **column a** is open. That is where the wires go.
5. Press evenly on both sides until it sits flat.

Only the left rails are used: red = **3.3 V**, blue = GND. If your breadboard prints numbers the other way round, count rows from the antenna end.

**If it doesn't fit,** use two breadboards side by side. Take off the two rails that face each other, and let the S3 bridge the gap, left pins on the left board. Use any free hole in the same row in place of column a. The row numbers and the firmware stay the same.

## 3. Wires

Unplug USB first. "a15" means column a, row 15. Rows match the S3's left pins from the antenna end; check each against the name printed on the S3.

| Row | S3 pin | Goes to |
|---|---|---|
| a1 | 3V3 | Red rail |
| a4 | 4 | Microphone SCK |
| a5 | 5 | Microphone WS |
| a6 | 6 | Microphone SD |
| a7 | 7 | Amplifier LRC |
| a8 | 15 | Amplifier BCLK |
| a9 | 16 | Amplifier DIN |
| a10 | 17 | Knob CLK |
| a11 | 18 | Knob DT |
| a12 | 8 | Knob SW |
| a15 | 9 | Screen CS |
| a16 | 10 | Screen RESET |
| a17 | 11 | Screen A0 |
| a18 | 12 | Screen SDA |
| a19 | 13 | Screen SCK |
| a22 | GND | Blue rail |

Leave rows 2, 3, 13, 14, 20 and 21 empty. The S3 pins named 3 and 46 (rows 13 and 14) affect start-up.

| Rail | Goes to |
|---|---|
| Red (3.3 V) | Screen VCC, screen LED, knob +, microphone VDD, amplifier Vin |
| Blue (GND) | Screen GND, knob GND, amplifier GND, microphone GND, microphone L/R |

- **Nothing here uses 5 V.** 5 V on the microphone destroys it. 5 V on the knob would reach the S3's pins.
- **Louder, later:** if your 5V pin (row 21) reads about 5 V, you can move the amplifier's Vin there from the red rail. Move only that wire.
- The amplifier's **SD** and **GAIN** pins stay empty. Its SD is not the microphone's SD.
- The speaker goes in the amplifier's screw terminals. **Never connect either speaker wire to GND.**
- Keep the small sound hole in the microphone uncovered, and keep the microphone away from the speaker.
- Don't let the loose boards touch each other or anything metal.

**Before plugging in:** with the meter on continuity, check that the red rail and the blue rail don't beep against each other.

## 4. Flash the S3

Use a USB-C **data** cable. Start with the port marked **USB**; the other one, marked UART or COM, also works for uploading.

Find the port:

```bash
arduino-cli board list
```

Build and upload, from the repository folder:

```bash
arduino-cli compile --upload -p /dev/cu.usbmodemXXXX --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi" hardware/firmware/Remi_Device
```

**On the UART/COM port,** use `CDCOnBoot=default` instead of `CDCOnBoot=cdc` in that command. Otherwise the board runs, but the Serial Monitor and YSF Lab get nothing from it.

If the upload can't connect, hold **BOOT**, tap **RST**, release **BOOT**, and try again. Libraries: Adafruit ST7735 and ST7789, Adafruit GFX, ArduinoJson 7.

## 5. Bring it up one part at a time

Unplug between steps. Open the Serial Monitor at 115200.

| Add | You should get | If not |
|---|---|---|
| S3 alone | "Remi ready" in the Serial Monitor | Press RST. Check the cable carries data |
| Screen | The boot animation | White screen: check A0, CS and RESET. Coloured noise: lower `TFT_SPI_HZ` to 8 MHz. Upside down: set `TFT_ROTATION` to 2. Both are in `config.h` |
| Knob | Turning changes pages, pressing opens, holding goes back | Turns the wrong way: swap CLK and DT |
| Amplifier and speaker | Boot music. Send `t` for a test tone | Check Vin has 3.3 V, then BCLK, LRC and DIN. If the board restarts on loud sounds, lower `SPEAKER_VOLUME` or use a 2 A charger |
| Microphone | Bars move while you talk (needs step 6) | Check L/R is on GND, then SCK, WS and SD. Bars barely move: raise `MIC_GAIN` |

## 6. Wi-Fi and voice

1. Remi starts a network called **Remi-Setup** (password `cookwithremi`). Join it, or scan the code on the Connect page.
2. Open `http://192.168.4.1/setup`. Enter your 2.4 GHz Wi-Fi, the Remi API address and a **Gemini API key** from [Google AI Studio](https://aistudio.google.com).
3. Leave the Remi email and password empty to pair with a code from the app instead.
4. After the restart, open **Ask Remi**, press the knob, talk, and press again when you're done. Remi answers out loud and on the screen, in English or Arabic. He can also open a recipe or add to your shopping list. Hold the knob to stop.

About the key:
- Type it on the setup page, not in the code. It is stored unencrypted in the S3's flash, so make a key only for Remi and set a spending limit.
- The setup page is plain HTTP. Do this at home, not on shared Wi-Fi.
- What you say goes to Google. Sound is kept and sent only between your two presses. Google may charge for use.

| Remi says | Do this |
|---|---|
| Check the Gemini key and model | Retype the key. The model is on the setup page (default `gemini-live-1`) |
| Can't reach Gemini | Check the Wi-Fi has internet |
| Gemini is busy or over quota | Wait, or check the quota in Google AI Studio |
| I didn't catch that | Talk closer to the microphone, then press again |

## 7. Later: the camera

The ESP32-CAM stays on its own MB board with its own USB power. No wires go to the S3.

1. Copy `firmware/Remi_Cam/secrets.example.h` to `secrets.h`. Fill in the same Wi-Fi, and a `CAM_KEY` of at least 16 characters (`openssl rand -hex 16` makes one).
2. Upload:
   ```bash
   arduino-cli compile --upload -p /dev/cu.usbserial-XXXX --fqbn esp32:esp32:esp32cam hardware/firmware/Remi_Cam
   ```
3. Type the same key on Remi's setup page.
4. Open **Scan** on Remi. The preview comes from the camera, and pressing takes the picture. Reading the picture needs the Remi API running.

If there is no picture, check that both boards are on the same network. Guest networks often block devices from seeing each other.

## 8. Later: battery

**Don't connect the battery to this USB build.** The cell gives 3.0–4.2 V, which is not 5 V, and the TP4056 only charges; it doesn't raise the voltage. You need a small 5 V boost converter (such as an MT3608) and a switch.

1. **Check the plug with a meter.** Battery plugs have no standard polarity, and a reversed one destroys the charger.
2. Battery + and − to TP4056 **B+** and **B−**.
3. TP4056 **OUT+** and **OUT−** to the boost converter's input.
4. Set the boost output to **5.0 V with nothing else connected**.
5. Boost output + through the switch to the S3's 5V pin, and − to the blue rail.
6. Never have the boost converter and the S3's USB connected at the same time. Switch the battery off before flashing.
7. Use a TP4056 board with the protection chips and OUT pads. It normally charges at 1 A, which is the most a 1000 mAh cell usually takes; check the cell's datasheet, or fit a larger RPROG resistor for a gentler charge.
8. Never charge a swollen, hot or dented cell, and don't leave the first charge unattended.
