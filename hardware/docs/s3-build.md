# Build Remi 2.0 with the ESP32-S3

> This is the earlier breadboard guide. For carrier 4.2 or 4.2C, follow the [handheld handbook](../pcb-v42/IMPLEMENTATION.md) and [wiring booklet](../pcb-v42/remi-v4.2-assembly.pdf). The USB, battery, amplifier and camera instructions differ.

Screen, knob, speaker and microphone around **one small breadboard**, powered over USB. The battery and the camera come later (sections 8 and 9). The 3D version of this page, with every wire and the real screen running, is the **ESP32-S3** view of the [simulator](../sim/README.md) (`#s3`). To change the wiring yourself, open [`remi-2.0.ysflab`](../remi-2.0.ysflab) in [YSF Lab](https://github.com/yousssssssssef/ysf-lab).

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
arduino-cli compile --upload -p /dev/cu.usbmodemXXXX --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=esp_sr_16,PSRAM=opi" hardware/firmware/Remi_Device
```

**On the UART/COM port,** use `CDCOnBoot=default` instead of `CDCOnBoot=cdc` in that command. Otherwise the board runs, but the Serial Monitor and YSF Lab get nothing from it.

The partition scheme `esp_sr_16` leaves room for the "Hey Remi" speech model, which this command uploads too (3.3 MB, so the first upload takes longer). Coming from an earlier version, your Wi-Fi, account and key stay saved.

If the upload can't connect, hold **BOOT**, tap **RST**, release **BOOT**, and try again. Libraries: Adafruit ST7735 and ST7789, Adafruit GFX, ArduinoJson 7.

## 5. Bring it up one part at a time

Unplug between steps. Open the Serial Monitor at 115200.

| Add | You should get | If not |
|---|---|---|
| S3 alone | "Remi ready" in the Serial Monitor | Press RST. Check the cable carries data |
| Screen | The boot animation | White screen: check A0, CS and RESET. Coloured noise: lower `TFT_SPI_HZ` to 8 MHz. Upside down: set `TFT_ROTATION` to 2. Both are in `config.h` |
| Knob | Turning changes pages, pressing opens, pressing and turning changes the volume | Turns the wrong way: swap CLK and DT |
| Amplifier and speaker | Boot music. Send `t` for a test tone | Check Vin has 3.3 V, then BCLK, LRC and DIN. If the board restarts on loud sounds, lower the volume or use a 2 A charger |
| Microphone | The Serial Monitor says `Listening for "Hey Remi"`. Say it, and Remi answers "I'm all ears" | Nothing happens: look for `Heard "hey remi"` in the Serial Monitor. Check L/R is on GND, then SCK, WS and SD. Bars barely move: raise `MIC_GAIN` |

## 6. Wi-Fi and voice

1. Remi starts a network called **Remi-Setup** (password `cookwithremi`). Join it, or scan the code Remi shows (**More > Phone setup**).
2. Open `http://192.168.4.1/setup`. Enter your 2.4 GHz Wi-Fi, the Remi API address and a **Gemini API key** from [Google AI Studio](https://aistudio.google.com).
3. Leave the Remi email and password empty to pair with a code from the app instead.
   - **Over the USB cable instead:** close the Serial Monitor and run `python3 hardware/tools/setup_remi.py`. It lists the networks Remi can see and asks for your Wi-Fi password, key and account.
   - **To try it with made-up food:** with the Remi API running on this computer, run `node hardware/tools/demo_kitchen.mjs`, then `python3 hardware/tools/setup_remi.py --demo "<Wi-Fi name>"`. This keeps the Wi-Fi password and key already on Remi.
4. After the restart, talk to Remi from any page:
   - **Hold the knob**, talk, and let go. Remi answers out loud and on the screen, in English or Arabic.
   - Or say **"Hey Remi"** and carry on talking. He answers after you pause for a second.
   - Press the knob to stop him.

He can set and stop timers, move through recipe steps, open pages and recipes, look up food for the shopping list, change the volume and start the game. Using up or throwing out food still needs a press of the knob.

**Without a key or Wi-Fi** Remi understands a small set of English commands by himself, after "Hey Remi" or while you hold the knob: "five minute timer" (also 1, 2, 3, 8, 10, 15, 20, 30 and 45 minutes, and "one hour timer"), "cancel all timers", "open kitchen", "open recipes", "open shopping list", "open timers", "go home", "go back", "what can I cook", "what should I use first", "what is on my list", "what is planned today", "play a game", "volume up" and "volume down". While you cook, "next step", "previous step" and "start the timer" work without "Hey Remi", and so does "stop" when a timer rings.

Turn "Hey Remi" off under **More**. If it triggers too easily or not enough, change `WAKE_SURE` in `wake.cpp`; the Serial Monitor shows how sure he was each time. A clear "Hey Remi" scores only about 0.14 to 0.45, so small changes matter.

About the key:
- Type it on the setup page, not in the code. It is stored unencrypted in the S3's flash, so make a key only for Remi and set a spending limit.
- The setup page is plain HTTP. Do this at home, not on shared Wi-Fi.
- What you say goes to Google. "Hey Remi" is recognised on the device. Sound is sent only while you hold the knob, or from just before "Hey Remi" until you stop talking. Google may charge for use.

| Remi says | Do this |
|---|---|
| Check the Gemini key and model | Retype the key. The model is on the setup page (default `gemini-live-1`) |
| Can't reach Gemini | Check the Wi-Fi has internet |
| Gemini is busy or over quota | Wait, or check the quota in Google AI Studio |
| I didn't catch that | Talk closer to the microphone, then try again |
| Offline I know... | He has no Wi-Fi or key, and didn't recognise one of his own commands |

**If Remi restarts while talking or just after switching on**, look in the Serial Monitor for `Brownout detector was triggered`: the 3.3 V supply dipped. Wi-Fi power is already turned down for this (`RADIO_POWER` in `backend.cpp`, 8.5 dBm). Put a capacitor of about 470 µF across 3.3 V and GND, with its striped leg on GND, before giving the amplifier power.

## 7. New software over Wi-Fi

After the first upload over USB, you can update without a cable:

1. Build the file:
   ```bash
   arduino-cli compile --output-dir remi-build --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=esp_sr_16,PSRAM=opi" hardware/firmware/Remi_Device
   ```
2. On Remi, open **More > Update**. He shows a six-digit code that works for ten minutes, while that page is open.
3. On a computer on the same Wi-Fi, open `http://remi.local/update`, type the code and choose `remi-build/Remi_Device.ino.bin`.

An interrupted or damaged upload leaves the old software in place. Use USB if the speech model changes.

## 8. Camera

The S3 defaults to the [wired SPI camera on the carrier](../pcb/README.md). Follow that guide for the seven wires, scan lights and separate camera firmware. Skip the wireless instructions below for this build.

### Optional wireless breadboard version

Set `REMI_CAM_WIRED` to `0` in `firmware/Remi_Device/config.h` and rebuild the S3.

The ESP32-CAM stays on its own MB board with its own USB power. No wires go to the S3.

1. Copy `firmware/Remi_Cam/secrets.example.h` to `secrets.h`. Fill in the same Wi-Fi, and a `CAM_KEY` of at least 16 characters (`openssl rand -hex 16` makes one).
2. Upload:
   ```bash
   arduino-cli compile --upload -p /dev/cu.usbserial-XXXX --fqbn esp32:esp32:esp32cam hardware/firmware/Remi_Cam
   ```
3. Type the same key on Remi's setup page.
4. Open **Scan** on Remi. The preview comes from the camera, and pressing takes the picture. Reading the picture needs the Remi API running.

**Scan lights (optional).** Two white LEDs beside the lens come on while a photo is taken. Unplug the camera before wiring:

- Camera 5V to a 100 Ω resistor, then to the LED's long leg. Do this once per LED.
- Both short legs to the collector of an NPN transistor (2N3904 or similar). Emitter to GND.
- Camera IO13 through 1 kΩ to the base.

Photos are 1600×1200. After you press Snap, hold still until Remi says "Reading it...": he waits half a second for the knob press to settle, then the camera adjusts to the light. The lens must be focused at about 15 cm, or close photos stay blurred.

If there is no picture, check that both boards are on the same network. Guest networks often block devices from seeing each other.

## 9. Later: battery

**Don't connect the battery to this USB build.** The cell gives 3.0–4.2 V, which is not 5 V, and the TP4056 only charges; it doesn't raise the voltage. You need a small 5 V boost converter (such as an MT3608) and a switch.

1. **Check the plug with a meter.** Battery plugs have no standard polarity, and a reversed one destroys the charger.
2. Battery + and − to TP4056 **B+** and **B−**.
3. TP4056 **OUT+** and **OUT−** to the boost converter's input.
4. Set the boost output to **5.0 V with nothing else connected**.
5. Boost output + through the switch to the S3's 5V pin, and − to the blue rail.
6. Never have the boost converter and the S3's USB connected at the same time. Switch the battery off before flashing.
7. Use a TP4056 board with the protection chips and OUT pads. It normally charges at 1 A, which is the most a 1000 mAh cell usually takes; check the cell's datasheet, or fit a larger RPROG resistor for a gentler charge.
8. Never charge a swollen, hot or dented cell, and don't leave the first charge unattended.
