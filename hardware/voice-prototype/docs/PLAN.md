# Remi Gemini Live implementation plan

Goal: stream device speech through a Mac bridge to Gemini Live, display progressive answers and factual meal/nutrition views on the ST7735 and an identical WebAssembly screen, and keep phone knob control.

Architecture: Node HTTP/WebSocket bridge keeps the Gemini key on the Mac. An opt-in voice build in the existing firmware uses the proven ESP32-CAM microphone wiring and portable RGB565 renderer. Browser and device share one bounded turn state. A clearly labelled sample kitchen permits UI testing without credentials; live mode requires a Gemini key. A read-only GraphQL adapter supplies authenticated household context when configured.

Design authorization: user selected Gemini Live and requested implementation, simulator, flash build, mascot, meals and nutrition. Decisions: voice build is opt-in; no kitchen mutations; ESP speaker disabled to preserve mic pins; Gemini speech plays on Mac/phone. Live transcript is optional and throttled; answer has priority. Existing TFT fonts are ASCII, so screen summaries use English; phone preserves full-language text. Never claim cloud/hardware validation without evidence.

Review focus: no credentials in client payloads; sample data never presented as real; no invented nutrition; bounded frames and 30-second turns; release during connection cannot leave capture running; source ownership; disconnected audio fails visibly.

- [x] Bridge protocol and lifecycle: node:test for manual activity, tools, ownership, limits, failure paths; fail before implementation, then pass.
- [x] Portable display and simulator: host test for paging, meal navigation, missing nutrition, partial answers; build actual UI to WASM and inspect browser.
- [x] Guarded ESP32-CAM integration: provisioning, I2S streaming, WebSocket transport. Compile voice and normal builds; export binaries and hashes.
- [x] End-to-end simulator tests, documentation, final review and deliverables. Live service test needs a locally supplied key; physical flash remains user-controlled.

Ruling: Content project is not a Git worktree; use additive prototype files and a guarded firmware entry point rather than committing unrelated content. Implement inline as requested. This plan records implementation choices, not a new approval gate.

Completed: 17 Node tests and sanitizer display check pass; voice and normal firmware compile. Final review found four issues, all resolved and regression checked. Gemini-key/cloud and physical board checks are external prerequisites, clearly documented in VERIFICATION.md.

## Follow-up: Arabic and cooking (user authorized implementation)
Use only explicit en/ar session languages with a reconnect on language changes. Shape/wrap Arabic on the Mac using Noto Naskh glyph metrics and Unicode bidi; send visual lines to the same C++ renderer on browser/ESP. Selecting a meal opens source ingredients and a bounded step index; Next/Back/Repeat and voice tools change exactly one step. Gemini narrates only the current verified recipe content. Recipe illustrations are labelled and optional; no invented recipe photos or cooking instructions for missing source steps. Preserve existing microphone lifecycle tests, add language/layout/cooking regressions, rebuild WASM and ESP, refresh guide/package.

Follow-up complete: 25 Node tests, native sanitizer display checks, Arabic/cooking browser checks and voice/normal firmware compiles pass. Final review corrected ordinary-answer visibility during cooking and retained same-stage Arabic narration. Updated voice image is 46% flash, 21% static RAM. Live cloud narration/language compliance and physical TFT/mic behavior remain bench checks.

## Follow-up: playback clock and large live captions
Observed root cause: reproduced the actual old playAudio function with a 10-second fast PCM burst; the 6-second queued-audio guard cleared valid speech. Text/menu timing followed generation rather than playback. Replace source scheduling with a bounded AudioWorklet PCM FIFO, render-thread playback progress and a single controlling-browser speaker. Shared TFT captions use a 24px headline font, three-line phrase windows and active-word emphasis driven by played PCM, with approximate word alignment inside transcript/audio segments. Keep text stationary while reading; phrase changes and mascot/level feedback provide motion. Reduced-motion preference removes pulse/bob. English/Arabic shaping and manual reading remain supported. Add burst/resampling/reset/clock/caption tests, verify simulator and rebuild firmware. No forced speedup or extra model calls.

Playback/caption follow-up complete: exact six-second reset reproduced; rejected busy Talk/Ask resets reproduced and fixed; AudioWorklet FIFO and actual played clock added. 34 tests and sanitizer display checks pass. Recorded English/Arabic browser previews exercised real playback and highlighting with no console errors. Voice firmware compiles at54% flash/22% static RAM; live Gemini and physical-board checks remain external.

## Follow-up: scan-to-pair connectivity
Replace manual IP/port/token entry with a Mac pairing QR/code (bridge credentials only, no home Wi-Fi password), plus a TFT Wi-Fi join QR. The ESP setup page consumes the pairing link fragment locally, offers scanned 2.4GHz SSIDs and asks only for the home Wi-Fi password. Save once in the existing remivoice NVS namespace. Advertise a non-secret instance ID over _remivoice._tcp; paired ESPs discover matching instances and recover Mac IP changes only while disconnected. Retain authenticated WebSockets and the manual fallback. Add a phone-remote QR on Mac for opening control without typing a URL. Never advertise the token or Gemini key over mDNS, log them, or put them in public artifacts. The user authorized the easier pairing flow; implement without another approval gate. Verify encoded handoff/auth/advertisement, setup-page behavior, QR generation, firmware compile and browser wizard. Physical phone QR join/mDNS reconnection remains a bench check.
