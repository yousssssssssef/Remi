# Verification — 29 November 2026

## Bridge and Gemini protocol

`npm test`: **34 passed, 0 failed**. Tests cover explicit activity boundaries; input/output transcriptions in one event; exact recipe/known-nutrition tools; PCM size/alignment; thought-text exclusion; authentication and cross-origin denial; demo navigation; missing-key feedback; source ownership; final ESP audio before stop acknowledgement; release during connection; actual WebSocket adapter messages; account context and logged macros; no silent account-to-sample fallback; stale prewarm rejection; same-controller cancel/restart races. Regressions were reproduced failing before their fixes. Follow-up coverage includes only en/ar settings, session reset and per-turn language instructions, Arabic joining/bidi with intact numerals and TFT-width wrapping, ingredients-first cooking, bounded Next/Previous/Repeat, one voice transition per turn, keeping unrelated answers visible while retaining cooking progress, saved Arabic stage narration, and repeating the same stage after changing language.

Provider transport was exercised against a local WebSocket test server. This verifies protocol construction and lifecycle, not acceptance by Google's live service. The updated build has not been tested against Gemini with a key; cloud handshake, live microphone recognition and actual end-of-speech latency remain unverified.

## Display and simulator

`zsh tools/build-sim.sh`: passed. The portable C++ renderer compiles to `web/voice.wasm`. Native renderer tests run with AddressSanitizer and UndefinedBehaviorSanitizer, exercising answer pagination, extreme selection/page values, missing nutrition, and the UTF-8 Arabic glyph renderer.

Browser checks on localhost: breakfast demo, selected meal, macro wheels, actual rendered canvas, phone controls, a 1280px Mac viewport and 420px phone viewport, missing Gemini key feedback, and returning from Live to Demo. The Arabic follow-up also verified RTL ingredients, labelled meal artwork, Next to step 1, and joined Arabic on the actual WASM framebuffer at a 420px phone viewport. No API key or microphone recording was used during these browser checks.

UI review: increased tiny text to at least 12px, strengthened text on the gold surface, and replaced colored shadow tint with neutral elevation. Scoped detector exceptions retain Remi's existing PAPER cream palette and the intentional inset rotary ring/canvas construction; screenshot inspection verified adequate control padding. No other design warning is intentionally outstanding. The TFT's smaller pixel fonts are physical-screen assets, separate from browser body text.

## ESP32-CAM build

ESP32 Arduino core **3.3.13**, Adafruit GFX **1.13.0**, ST7735 **1.12.0**, BusIO **1.17.4**, ArduinoJson **7.4.3**, WebSockets **2.7.2**.

Voice prototype: **1,722,392 bytes of program storage (54% of 3,145,728)**; static RAM **73,684 bytes (22%)**, leaving **253,996** before runtime allocations. Flags: `-DREMI_BOARD=2 -DREMI_VOICE_PROTOTYPE=1`. Exact flash-file sizes and SHA-256 hashes are in `build/esp32-cam/build-info.json`.

Normal firmware regression compile, without the voice flag: **2,079,677 bytes (66%)**, static RAM **94,568 bytes (28%)**. It remains selectable using its existing build command.

The board has not been flashed by this task. Physical TFT output, mic electrical behavior, DMA loss under Wi-Fi load, AP provisioning, flash verification and real Gemini speech need the following bench check.

## First live bench check

1. Add the Gemini key on localhost, select Live, and try a short typed question; confirm live answer and audio, not Demo.
2. Select This Mac, hold Talk, ask a short question, release; check transcript, answer and displayed release-to-first-text measurement. Repeat with your actual language and kitchen background noise.
3. Flash the ESP with mic WS/SD disconnected for upload; remove programmer serial/IO0 jumpers and restore microphone wiring afterward.
4. Provision the ESP from Remi-Voice-Setup, then confirm the Mac UI reports ESP connected. Select ESP microphone; ask the same question from the phone control. Confirm the tail of the question is not cut off.
5. Check Left/Right/Select/Back, screen pagination, cancellation mid-turn, release during connection, network disconnect and retry. Confirm capture stops after the 30-second cap.
6. Configure the real account connection, restart the bridge, verify YOUR KITCHEN, and compare an answer to known inventory. Check today's nutrition against recorded data. Recipe nutrition may remain unknown.

No claim of finished hardware validation, dialect accuracy or a guaranteed response time is made before those checks.

## Arabic/cooking follow-up bench check

Choose English and Arabic in turn, then verify real Gemini never drifts into Spanish on your recordings. The native-audio API does not expose a hard language-code lock; selected-language system/per-turn instructions and session reset are implemented, and actual model compliance still needs a live trial. Open a recipe, hear ingredients, advance exactly one stage, repeat it, ask an unrelated inventory question, then return to cooking. Test an account recipe without saved Arabic text and confirm its translated narration stays on the display. Sample meal images are labelled illustrations shown on Mac/phone, not photos on the TFT.

## Playback and large-caption follow-up

Reproduced the actual old client player with a ten-second PCM burst while playback time had not advanced: one queue clear and the exact reported six-second warning. The render-thread FIFO now retains that burst; PCM tests check 24 kHz to 48 kHz resampling, a one-second played clock, reset and finite capacity. Behavior tests reproduced and fixed premature playback resets from rejected busy Talk and Ask.

Additional coverage: single-browser audio ownership, rejecting observer/stale/muted playback clocks, keeping caption priority past generation completion until audio ends, retaining the final phrase, English/Arabic large-caption bounds and joining, manual reading, monotonic word progress, and reduced-motion propagation. Native sanitizer checks render the 24px active-word view and verify reduced-motion frames stay byte-identical at different render times.

Browser verification on the local staging server: played recorded English and Arabic system-voice demos through the real AudioWorklet; observed the large caption and active-word pill advance, English completion, Arabic Pause/Resume, and no browser console errors. No microphone input or Gemini key was used for those checks. The preview is explicitly labelled recorded system voice, not Gemini. The UI detector returned no findings.

The latest firmware compiles; a physical ESP flash and a fresh live Gemini turn still need the bench check. Precise word alignment is not claimed: live transcript chunks do not provide word timestamps. The new renderer does not add a separate alignment API request.
