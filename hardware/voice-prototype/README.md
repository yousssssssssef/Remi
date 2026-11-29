# Remi: Gemini Live voice prototype

The prototype lives at `/Users/macbook/Content/HardwareExp/Projects/Remi-Device/voice-prototype`. Its firmware additions are next door in `firmware/Remi_Device`.

## Try it on your Mac

Open **http://localhost:8787** while the bridge is running. To start it later, double-click `Start Mac.command`, or run `npm start` inside this folder. Node.js 22+ is required; `npm ci` installs the WebSocket transport plus Arabic shaping and Unicode bidirectional layout libraries.

**Screen demo** works without credentials. It uses scripted answers and illustrative sample food/nutrition. Try **Breakfast ideas**, turn the blue outer ring or press Left/Right, then Select to open ingredients and the cooking guide. Use Nutrition in the recipe panel to see macro facts. In a recipe, Select advances one stage; turn to page long text. Back returns to meal choices; on the phone, Previous and Repeat control the current step. Nutrition rings show each macro's share of macro-derived energy, using 4 kcal/g for protein/carbohydrate and 9 kcal/g for fat. They are not goal-completion or nutritional adequacy scores.

For real Gemini speech:

1. On the Mac, open **Setup**, paste a Gemini API key, and save. The key is held in server memory; it is never sent to the browser or firmware. Alternatively copy `.env.example` to `.env` and set `GEMINI_API_KEY` before starting. Do not send the key in chat.
2. Choose **Gemini Live**. The bridge opens a persistent Gemini session before you press Talk. The default is `gemini-3.1-flash-live-preview`; change the model in Setup if your account exposes a different compatible Live model.
3. Choose **This Mac** as microphone. Hold the centre button (or Space outside inputs), allow browser microphone access, speak, then release. Text and voice answers arrive incrementally.
4. **Hear Remi here** controls browser playback. **Live words on screen** controls input transcript display on the simulator and ESP; answers stay enabled.

Gemini Live requires Internet and account access to the selected model. Free-tier quotas apply; the app does not silently switch to paid services or another provider. Google’s free-tier data-use terms apply to audio and context sent to Gemini. With no key, the demo remains available; it is not evidence of live AI latency.

## Large captions that follow the voice

Use **Play follow-along demo** in Screen demo to test the player and screen without a Gemini key. These are recorded local Mac system voices (English Samantha and Arabic Majed), not Gemini responses. The demo streams the recordings much faster than playback to exercise normal queueing; captions follow actual played PCM. Existing question buttons remain scripted text-only demos.

The original playback warning had a concrete cause: a six-second look-ahead guard cleared valid queued audio when Gemini generated faster than real time. The actual old `playAudio()` was reproduced with a ten-second PCM burst: it cleared the queue once and emitted the reported warning. The replacement uses an **AudioWorklet PCM FIFO**, resamples 24 kHz mono PCM to the real output rate, and advances its playhead on the audio render thread. It does not speed up speech, reset a normal backlog, or rely on main-thread source scheduling. The finite buffer holds up to 90 seconds; an exceptional overflow becomes a clear text fallback, not repeated mid-sentence resets.

Only the browser that starts the turn plays speech. A second Mac/phone tab observes the shared screen without playing a duplicate voice. The speaker sends playback position and PCM energy back to the Mac bridge; the ESP follows that clock. Finishing Gemini generation does not finish the visual speaking state: meal/nutrition views wait for queued speech to finish. Rejected busy Talk/Ask requests leave playback and its monotonic clock untouched. Only an accepted new turn, explicit Cancel/Mute, disconnect, or error clears it.

The physical TFT now uses **24-pixel DM Sans SemiBold for English and Noto Naskh Arabic for Arabic**, with three short lines per phrase. An unusually long word falls back to 16 pixels if needed to fit. The current word is white in a cobalt pill, using the existing Remi gold background. A phrase appears with a brief 160 ms fade; the current-word emphasis settles over 140 ms. The text stays in place while being read. The mascot and small speech dots respond to measured playback energy rather than the model's generation status.

- **Pause voice** pauses the actual audio context and its caption clock; press Resume to continue. It is enabled in the browser playing that turn.
- **Follow voice** keeps the shown phrase with playback. Turning Left/Right switches to manual reading; check Follow voice to rejoin the current spoken phrase. New turns resume following by default. The last phrase stays available after playback finishes.
- **Calm motion** removes caption fade/pulse and mascot movement. It defaults on when the browser requests reduced motion. Static highlighting still marks the current word.
- Turning **Hear Remi here** off discards the rest of that turn's sound. Turning it back on applies to the next answer; use Pause/Resume when you want to stop and continue the same utterance.

**Alignment limit:** Gemini Live supplies transcript chunks rather than word timestamps. Page/word positions are estimated within their audio spans, but progress is driven by actual played PCM, not text-arrival time or an independent timer. The committed word cursor does not rewind when more audio/transcript arrives. This is readable follow-along emphasis, not phoneme-accurate karaoke. No extra model or alignment-service call is added. OS/hardware audio-output latency and the ESP's network/display update cadence can add a small remaining offset.

Implementation: `web/pcm-queue.js`, `web/playback-worklet.js`, `captions.mjs` and `text-layout.mjs`; the shared C++ renderer receives shaped word positions and uses the same glyphs in WASM and on the ESP. Audio buffering lives on the Mac/phone, not in the ESP's small RAM. Refresh the browser and flash the new build to get the new physical-screen captions.

## Connect your actual kitchen

Without account configuration, Live clearly says **Sample kitchen**, even when real Gemini is answering. To use your household, set these server-only values in `.env` and restart:

```dotenv
REMI_GRAPHQL_URL=http://YOUR-MAC-IP:3000/graphql
REMI_ACCESS_TOKEN=YOUR_REMI_ACCESS_TOKEN
REMI_HOUSEHOLD_ID=YOUR_HOUSEHOLD_ID
REMI_TIMEZONE=Africa/Cairo
```

The adapter sends only read-only GraphQL queries using the existing bearer-token and `x-household-id` conventions. It loads inventory (up to 500 items), six recipe suggestions with missing ingredients/safety warnings, and today's logged calories/protein/carbohydrate/fat. Queries match the saved Remi backend schema. The API must be running separately. An expired access token must be replaced; automatic account token refresh/login is not part of this prototype.

Context loads when the Mac bridge starts; restart it after kitchen changes to refresh the snapshot. The UI shows the source. If a configured account cannot load, Live fails visibly rather than falling back to invented inventory. Demo always stays labelled sample, regardless of account configuration.

The current recipe schema has no recipe nutrition totals, so account meal facts may show **No measured data**. Ask for today's nutrition to show actual logged macros. Missing nutrition stays unknown; the model cannot fill graph values. Demo recipe numbers are explicitly illustrative, not dietary measurements.

## Flash your ESP32-CAM

Target: **AI Thinker ESP32-CAM / original ESP32**, 4 MB flash, Huge APP partition, Arduino ESP32 **3.3.13**, Adafruit GFX **1.13.0**, ST7735/ST7789 **1.12.0**, BusIO **1.17.4**, ArduinoJson **7.x**, WebSockets **2.7.2**. This is not an ESP32-S3 build.

The prebuilt app is `build/esp32-cam/Remi_Device.ino.bin`. Use the full Arduino upload command below for a normal installation; it writes the matching bootloader/partition table/app. Do not write an application-only `.bin` at address zero. For an existing matching huge-app layout, the application-only address is **0x10000**. A merged full-flash image is deliberately excluded from the deliverable because it can overwrite saved NVS settings.

Build again if needed:

```sh
zsh tools/build-firmware.sh
```

Find your USB port with Arduino IDE or `arduino-cli board list`, then:

```sh
zsh tools/flash.sh /dev/cu.YOUR-ESP-PORT
```

On this Mac the CLI is bundled at `/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli`; scripts accept `ARDUINO_CLI` to override it. Compile flags are `-DREMI_BOARD=2 -DREMI_VOICE_PROTOTYPE=1`. Without the voice flag, the original kitchen firmware remains available and compiles normally. The voice flag selects an experimental voice front end in the same project, rather than all of the old scan/cooking/account setup screens at once.

### Wiring and upload sequence

Keep the proven TFT: **SCK 14, MOSI/SDA 13, CS 15, DC/A0 2; RESET to 3V3**. Keep INMP441 **SCK 12, WS to U0T/GPIO1, SD to U0R/GPIO3**, VDD to **3V3**, GND and L/R to GND (left channel). TFT backlight/VCC use the established 3V3 setup. Power the ESP board through its proper 5V input; do not feed microphone VDD with 5V.

1. Unplug USB. Disconnect mic WS and SD from the ESP.
2. Restore the MB programmer’s U0T/U0R connections to the matching ESP sockets and connect IO0 to GND.
3. Reconnect USB, reset, and upload. Wait for flash verification.
4. Unplug USB. Remove IO0–GND and the MB serial jumpers. Reconnect mic WS → U0T and SD → U0R.
5. Keep the MB power connections, then reconnect USB/reset.

**Do not reconnect the old speaker amplifier in this build.** GPIO1/3 belong to the microphone. UART, speaker and camera are not started in voice mode. Speech output plays through the Mac/phone instead. No SD card or physical rotary encoder is required.

### Pair the board and phone

1. Start the Mac prototype and open **http://localhost:8787** → Setup → **Show pairing QR**.
2. Boot the flashed board. Scan the Wi-Fi QR on its screen with your phone to join **Remi-Voice-Setup** (no password to type).
3. Scan the **pairing QR** on the Mac. It opens the ESP setup page with the Mac address, port and token already filled in. (No camera? Use **Copy connection code instead** and paste it there.)
4. Pick your home Wi-Fi from the list and enter its password once. Save. The pairing QR never contains your Wi-Fi password or Gemini key.
5. Rejoin home Wi-Fi on the phone and scan the **phone remote** QR on the Mac. Bookmark it. The Mac and ESP must be on the same LAN; allow Node through the Mac firewall if asked. Guest Wi-Fi/client isolation can block the connection.

If the Mac's IP changes later, the ESP finds it again over local discovery (`_remivoice._tcp`, non-secret ID only), so you don't re-pair. Manual details remain under **Manual connection details** as a fallback.

6. Choose **ESP32 microphone** in the remote. Hold Talk on the phone while speaking toward the physical INMP441, then release. The phone sends controls; the ESP sends the audio.

The phone remote is hosted by the **Mac bridge**, not `remi.local`, in this voice build. Plain LAN HTTP is sufficient for controlling the ESP mic. A phone browser’s own microphone generally requires HTTPS; use the ESP source on the phone, or localhost on the Mac for browser capture.

The setup AP remains available for recovery and only accepts configuration requests addressed to its AP interface. Saved values use a separate `remivoice` NVS namespace. Bridge control is token protected and intended for a trusted home LAN; no Internet exposure or router forwarding is needed.

## What happens while you talk

```mermaid
sequenceDiagram
  participant Phone
  participant ESP as ESP32 + INMP441
  participant Mac as Mac bridge
  participant AI as Gemini Live
  Phone->>Mac: Hold Talk (ESP source)
  Mac->>AI: activityStart
  Mac->>ESP: Start capture
  loop 32 ms PCM chunks
    ESP->>Mac: 16 kHz mono PCM16
    Mac->>AI: Realtime audio
    AI-->>Mac: Partial input transcript (when available)
    Mac-->>ESP: Throttled screen state
  end
  Phone->>Mac: Release Talk
  Mac->>ESP: Stop + flush
  ESP->>Mac: Final PCM, then capture_stopped
  Mac->>AI: activityEnd
  AI-->>Mac: Answer transcript, audio, optional UI tool calls
  Mac-->>ESP: Progressive answer + mascot
  Mac-->>Phone: Text and generated speech
  AI-->>Mac: turnComplete
  Mac-->>ESP: Meal menu or nutrition view
```

The audio is streamed while you speak; there is no WAV upload or second transcription request. Release supplies an explicit speech boundary, avoiding a silence timeout. The ESP flush acknowledgement keeps its last chunk ahead of Gemini’s activityEnd. A persistent session and prefetched context avoid reconnecting/fetching all inventory per question. Transcripts share the same screen-state channel as answers and add no model request. They may arrive late from Gemini and are optional. Answers take display priority through actual speech playback; meal/nutrition screens appear after the playback queue finishes. The mascot reacts to the answer stream; this is not phoneme-level lip sync.

Choose **English** or **العربية** in the Language selector. Arabic uses Egyptian phrasing. Switching language cancels the current turn and discards the previous Gemini session (and repeats the current cooking stage in Live mode), so old language context is not carried forward. The selected language is reinforced in system instructions and before each audio/text turn. Native-audio Gemini chooses language itself and does not accept a forced `languageCode` setting; these instructions are the supported control, not a deterministic language filter. If recognition is unclear it is instructed to ask for repetition in the selected language, never guess Spanish.

The phone supports RTL Arabic text. For the 128×160 TFT, the Mac shapes connected Arabic forms, wraps against the generated Noto Naskh Arabic glyph metrics, and applies the Unicode bidirectional algorithm while keeping numbers/Latin runs in order. It sends compact visual text lines to the same C++ renderer in the simulator and ESP. This adds no translation call or audio buffering. Noto Naskh Arabic is bundled under its OFL license in `tools/fonts/OFL.txt`; generated font atlases are already included, so Python/Pillow is needed only to regenerate them.

Selecting a meal now opens its saved ingredients first. Next advances exactly one step; Previous, Repeat aloud and Ingredients are available on the phone. In Live mode Gemini narrates that one stage and waits. You can also hold Talk and say “next”, “repeat”, “go back”, or “what ingredients do I need?” (or their Arabic equivalents). Read-only cooking tools are validated against the selected recipe. At most one cooking transition is accepted per user turn. A recipe without saved instructions is not filled with invented steps.

In Demo, the written guide works in both languages without an AI service; it does not claim to produce AI speech. In Live, the spoken narration plays on the Mac/phone, as before. Sample recipes have English and Arabic ingredient/step text plus labelled meal illustrations. Those illustrations are not photographs. Actual recipe source text is preserved; Gemini is instructed to translate its current stage faithfully for narration. The saved Remi schema has no recipe image field. A trusted context adapter may supply `imageUrl` for a browser recipe picture, but the backend adapter does not fabricate a URL or a photo. The ESP displays the cooking text; images are shown on the phone/Mac.

Real kitchen recipe details (ingredients and ordered steps) are prefetched with the household context before recording, keeping recipe queries out of the audio stream. The prototype does not start automatic timers or advance on a clock; the cook controls progress explicitly.

The UI’s live latency is release-to-first-answer-text, measured at the Mac bridge; it is not full spoken-answer duration or TFT arrival time. Demo timing is explicitly labelled Demo. No 1–2 second guarantee is made.

## Implementation and boundaries

- `server.mjs`: authenticated LAN remote, shared turn state, source ownership, bounded audio, stop acknowledgement, cancellation, timers and session generations.
- `gemini.mjs`: raw Gemini Live WebSocket transport, explicit activity boundaries and manual tool responses. Provider errors do not expose keys.
- `context.mjs`: existing household API adapter. No new backend database/schema or kitchen mutations.
- `cooking.mjs`: bounded ingredients/step/completion state and source text.
- `layout.mjs`: measured wrapping, Arabic shaping/bidi, shared localized display lines.
- `core.mjs`: setup prompt, sample data, bounded transcripts and read-only screen tools. Gemini can choose recipe IDs or a nutrition subject; the bridge resolves all displayed data from context.
- `web/`: remote knob, browser PCM AudioWorklet, streaming speech playback and exact-framebuffer simulator. No browser speech-recognition substitute.
- `firmware/Remi_Device/voice_device.cpp`: guarded ESP hardware adapter; same proven I2S bit conversion/DC filter/fixed ×4 gain as the working recorder.
- `firmware/Remi_Device/voice_ui.cpp` and `voice_text.cpp`: portable answer, cooking, meal and nutrition screens with a UTF-8 glyph renderer using the actual Remi mascot masks, fonts and palette.
- `tools/wasm.cpp`: compiles that renderer unchanged to WebAssembly. The simulator is the actual pixel renderer, not a CSS approximation.

Audio turns are capped at 30 seconds; malformed/oversized PCM and conflicting owners are rejected. Stuck setup, cloud disconnects, missing acknowledgements and response timeouts become visible recoverable errors. Raw audio is streamed in memory, not written to a recording file; transcripts are not logged to disk. Browser/ESP state is cleared on cancellation/new turns. Keys may be retained only if you put them in the local `.env`; that file and the bridge token are excluded from deliverable archives.

To move to local models later, replace the `GeminiLive` adapter and its audio/text/tool event translation. The ESP PCM protocol, phone control and screen renderer can stay the same. Local ASR and an answering model are separate components; this prototype does not download either.

## Verification

Run `npm test` for protocol/lifecycle/context tests, and `zsh tools/build-sim.sh` for WASM compilation plus native AddressSanitizer/UndefinedBehaviorSanitizer display checks. `tools/build-firmware.sh` produces the flash build.

See `docs/VERIFICATION.md` for exact results and outstanding live/hardware checks. Screen demo tests are not a substitute for a real Gemini microphone turn.

References checked during implementation: [Gemini Live capabilities](https://ai.google.dev/gemini-api/docs/live-guide), [WebSocket protocol](https://ai.google.dev/api/live), [Live function calling](https://ai.google.dev/gemini-api/docs/live-tools), [pricing/free tier](https://ai.google.dev/gemini-api/docs/pricing/). Existing local wiring baseline: `Remi-HW/Repository/hardware/docs/recorder-setup.md`.
