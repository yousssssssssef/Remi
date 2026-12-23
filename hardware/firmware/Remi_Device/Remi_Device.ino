#if defined(REMI_VOICE_PROTOTYPE) && REMI_VOICE_PROTOTYPE
#include "voice_device.h"
void setup() { voiceDeviceBegin(); }
void loop() { voiceDeviceLoop(); }
#else
// Remi kitchen device: boot intro, then Home / Cook / Kitchen / Shopping / Timers / Play / More on a 1.8" ST7735,
// driven by a KY-040 rotary encoder, with Remi's voice and UI sounds on a MAX98357A speaker amp.
// Board and pins: config.h. Wi-Fi, API address and account: secrets.h (copy secrets.example.h).
// Build: ESP32S3 Dev Module (USB CDC On Boot: Enabled, Flash 16MB, Partition "ESP SR 16M (3MB APP/7MB SPIFFS/2.9MB MODEL)",
// PSRAM: OPI), or ESP32 Dev Module / AI Thinker ESP32-CAM with Partition Scheme "Huge APP (3MB No OTA)".
#include <WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <ESP_I2S.h>
#include <SPI.h>
#include "app_data.h"
#include "backend.h"
#include "camera.h"
#include "config.h"
#include "gfx.h"
#include "remote.h"
#include "store.h"
#include "synth.h"
#include "ui.h"
#include "voice.h"
#include "wake.h"
#if REMI_BOARD == REMI_ESP32_S3
#include <esp_ipc_isr.h>
#include <mbedtls/platform.h>
extern "C" {
#include <esp_private/mspi_timing_by_mspi_delay.h>
#include <esp_private/mspi_timing_types.h>
void mspi_timing_config_set_psram_clock(uint32_t mhz, mspi_timing_speed_mode_t mode, bool both);  // in esp_private/mspi_timing_config.h, which C++ can't read
}
#endif

AppData data;
SPIClass displaySPI(REMI_SPI_HOST);
Adafruit_ST7735 tft(&displaySPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
SemaphoreHandle_t dataMutex;
I2SClass i2s;
bool audioOn = false;

// ---------- platform hooks used by the portable UI ----------
uint32_t nowMs() { return millis(); }
bool localTime(struct tm *out) { return getLocalTime(out, 0) && out->tm_year > 120; }
void lockData() { xSemaphoreTake(dataMutex, portMAX_DELAY); }
void unlockData() { xSemaphoreGive(dataMutex); }
void playSfx(Sfx s, int arg) {
  if (audioOn) synth::play(s, arg);
}

// ---------- rotary encoder (interrupt-driven transition table, see HardwareExp rotary guide) ----------
static const int8_t QUAD_TABLE[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
portMUX_TYPE encMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint8_t encPrev = 3;
volatile int8_t encAcc = 0;
volatile int32_t encSteps = 0;

void ARDUINO_ISR_ATTR onEncoder() {
  uint8_t cur = (digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B);
  portENTER_CRITICAL_ISR(&encMux);
  encAcc = encAcc + QUAD_TABLE[(encPrev << 2) | cur];
  encPrev = cur;
  if (cur == 3) {  // detent rest state; accept one missed edge
    if (encAcc >= ENC_STEPS_PER_DETENT - 1) encSteps = encSteps + 1;
    else if (encAcc <= -(ENC_STEPS_PER_DETENT - 1)) encSteps = encSteps - 1;
    encAcc = 0;
  }
  portEXIT_CRITICAL_ISR(&encMux);
}

void pollInputs() {
  static bool down = false, turned = false, talking = false, sent = false;  // the knob's button, and what this press has become
  if (PIN_ENC_SW >= 0) {  // debounced: press on release; hold = talk until let go; turn while pressed = volume
    static bool stable = HIGH, lastRaw = HIGH;
    static uint32_t changedAt = 0, pressedAt = 0;
    bool raw = digitalRead(PIN_ENC_SW);
    uint32_t now = millis();
    if (raw != lastRaw) { lastRaw = raw; changedAt = now; }
    if (now - changedAt >= 25 && raw != stable) {
      stable = raw;
      down = stable == LOW;
      if (down) {
        pressedAt = now; turned = talking = false;
        sent = ui::pressAtOnce();
        if (sent) ui::input(ui::Input::Press);
      }
      else if (talking) { talking = false; ui::input(ui::Input::TalkEnd); }
      else if (!turned && !sent) ui::input(ui::Input::Press);
    }
    if (down && !turned && !talking && now - pressedAt >= TALK_HOLD_MS) { talking = true; ui::input(ui::Input::TalkStart); }
  }
  if (PIN_ENC_A >= 0) {
    portENTER_CRITICAL(&encMux);
    int32_t steps = encSteps;
    encSteps = 0;
    portEXIT_CRITICAL(&encMux);
    if (steps && down) turned = true;
    bool volume = down && !ui::pressAtOnce();
    if (talking) steps = 0;  // a hand that slips while talking changes nothing
    for (; steps > 0; --steps) ui::input(volume ? ui::Input::VolumeUp : ui::Input::Right);
    for (; steps < 0; ++steps) ui::input(volume ? ui::Input::VolumeDown : ui::Input::Left);
  }
  RemoteEvent e;  // phone/Mac remote and the voice task
  while (remoteNext(e)) {
    if (e.kind == 'l') ui::input(ui::Input::Left);
    else if (e.kind == 'r') ui::input(ui::Input::Right);
    else if (e.kind == 'p') ui::input(ui::Input::Press);
    else if (e.kind == 'h') ui::input(ui::Input::Back);
    else if (e.kind == 't') ui::input(ui::Input::TalkStart);
    else if (e.kind == 'e') ui::input(ui::Input::TalkEnd);
    else if (e.kind == 'u') ui::input(ui::Input::VolumeUp);
    else if (e.kind == 'd') ui::input(ui::Input::VolumeDown);
    else if (e.kind == 'c') remoteCommandDone(ui::command(e.text));
    else if (e.kind == 'o') ui::showRecipe(e.text);
    else if (e.kind == 's') {
      int mode = atoi(e.text);
      ui::photoArrived(mode);
      lockData(); data.scan = Job::Working; unlockData();
      backendRequest(Request::Scan, mode);
    } else ui::textInput(e.kind == 'a' ? ui::TextKind::Add : ui::TextKind::Ask, e.text);
  }
  while (Serial.available()) {  // keyboard stand-in for the knob (Serial Monitor, 115200)
    char c = Serial.read();
    if (c == 'a') ui::input(ui::Input::Left);
    if (c == 'd') ui::input(ui::Input::Right);
    if (c == 's') ui::input(ui::Input::Press);
    if (c == 'b') ui::input(ui::Input::Back);
    if (c == 'v') { static bool on = false; on = !on; ui::input(on ? ui::Input::TalkStart : ui::Input::TalkEnd); }
    if (c == 'c') ui::toggleColorTest();
    if (c == 'T') setClock(Serial.parseInt());  // T and the seconds since 1970
    if (c == 'N') remoteSerialNetworks();  // N and W: tools/setup_remi.py
    if (c == 'W') remoteSerialSetup(Serial.readStringUntil('\n'));
    if (c == 't') playSfx(Sfx::TestTone);  // 10 s tone for checking the speaker wiring
  }
}

// ---------- audio ----------
// I2S starts once and runs continuously (silence between sounds), in true stereo: on the original ESP32 the
// driver's 16-bit mono mode silently becomes stereo, so mono samples would be mis-framed. Each sample goes
// to both channels. On the CAM, IO4 (LRC) also drives the flash LED, which glows while I2S runs: tape over it.
volatile bool audioHold = false, audioHeld = false;

// On the CAM the camera's clock is IO0, the speaker's DIN: I2S stops while the camera runs.
void audioPause(bool paused) {
  if (!audioOn) return;
  if (paused) {
    if (audioHold) return;
    audioHold = true;
    while (!audioHeld) delay(2);  // let the audio task finish its current write
    i2s.end();
  } else if (audioHold) {
    i2s.setPins(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DOUT);
    i2s.begin(I2S_MODE_STD, synth::RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    audioHeld = false;  // cleared first, so the next pause waits for the task to really stop
    audioHold = false;
  }
}

void audioTask(void *) {
  static int16_t mono[256], stereo[512], speech[256];
  for (;;) {
    if (audioHold) { audioHeld = true; delay(10); continue; }
    synth::render(mono, 256);
    int spoken = voiceRead(speech, 256);
    for (int i = 0; i < spoken; ++i) mono[i] = int16_t(constrain(int(mono[i]) + speech[i], -32768, 32767));
    for (int i = 0; i < 256; ++i) stereo[2 * i] = stereo[2 * i + 1] = mono[i];
    i2s.write((const uint8_t *)stereo, sizeof stereo);  // blocks at the sample rate
  }
}

// ---------- health: the speech model and Wi-Fi together have crashed this board, so a crash must not become a loop ----------
RTC_NOINIT_ATTR uint32_t crashMagic, crashes;  // survive a restart, not a power cut
uint32_t slowestFrame = 0, frames = 0, drawUs = 0, sendUs = 0, sentPixels = 0;

uint32_t wakeDelayAfterCrashes() {  // how long to run without the speech model: 10 minutes more for every crash in a row
  esp_reset_reason_t why = esp_reset_reason();
  if (crashMagic != 0x52454D49 || why == ESP_RST_POWERON) { crashMagic = 0x52454D49; crashes = 0; }
  if (why == ESP_RST_PANIC || why == ESP_RST_INT_WDT || why == ESP_RST_TASK_WDT || why == ESP_RST_WDT || why == ESP_RST_BROWNOUT) ++crashes;
  Serial.printf("Restart reason %d, %u crashes since power-on\n", int(why), unsigned(crashes));
  return min<uint32_t>(crashes, 6) * 600000;
}

void reportHealth() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 10000) return;
  int peak, room;
  voiceHearing(peak, room);
  Serial.printf("Health: up %us, %u crashes, %.1f fps, draw %.1f ms, send %.1f ms (%u%% of the screen), slowest %u ms, free %u KB (lowest %u, largest %u), PSRAM %u KB, ears %u%% busy, loudest %d, room %d, Wi-Fi %d dBm\n", unsigned(now / 1000), unsigned(crashes),
                frames * 1000.f / (now - last), drawUs / 1000.f / max<uint32_t>(frames, 1), sendUs / 1000.f / max<uint32_t>(frames, 1),
                unsigned(uint64_t(sentPixels) * 100 / (gfx::W * gfx::H) / max<uint32_t>(frames, 1)), unsigned(slowestFrame), unsigned(ESP.getFreeHeap() / 1024), unsigned(ESP.getMinFreeHeap() / 1024),
                unsigned(ESP.getMaxAllocHeap() / 1024), unsigned(ESP.getFreePsram() / 1024), wakeLoad(), peak, room, WiFi.status() == WL_CONNECTED ? int(WiFi.RSSI()) : 0);
  last = now; frames = slowestFrame = drawUs = sendUs = sentPixels = 0;
}

#if REMI_BOARD == REMI_ESP32_S3
// The board froze every few minutes: Wi-Fi's bursts disturb the PSRAM at its full 80 MHz, a read never finishes, and the
// processor waits for ever. Measured with Wi-Fi sending: at 80 MHz only 3 of the 14 read timings work, at 40 MHz 11 do.
// So run it at 40 MHz, with a timing from the middle of the good ones.
void IRAM_ATTR steadyMemory() {
  constexpr uint8_t TIMING = 6;
  static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
  static mspi_timing_config_t timings;
  mspi_timing_get_psram_tuning_configs(&timings);
  portENTER_CRITICAL(&mux);
  esp_ipc_isr_stall_other_cpu();
  mspi_timing_psram_set_best_tuning_config(&timings, TIMING);
  mspi_timing_config_set_psram_clock(40, MSPI_TIMING_SPEED_MODE_NORMAL_PERF, false);
  mspi_timing_psram_config_set_tuning_regs(false);
  esp_ipc_isr_release_other_cpu();
  portEXIT_CRITICAL(&mux);
}
#endif

void setup() {
#if REMI_BOARD == REMI_ESP32_CAM
  // U0T (GPIO1) carries the speaker's BCLK, so serial TX moves to GPIO33, the CAM's onboard red LED
  // (logs show up as blinks). RX stays on U0R, so the keyboard controls still work.
  Serial.begin(115200, SERIAL_8N1, 3, 33);
#else
  Serial.setRxBufferSize(1024);  // a whole line of settings can arrive during one slow frame
  Serial.begin(115200);
#endif
  Serial.println("Remi ready. Serial keys: a = left, d = right, s = press, b = back, v = talk / send, c = colour test, t = test tone");
#if REMI_BOARD == REMI_ESP32_S3
  steadyMemory();
  mbedtls_platform_set_calloc_free(ps_calloc, free);  // a secure connection needs over 40 KB, which the screen now uses
#endif
  uint32_t wakeAfter = wakeDelayAfterCrashes();
  dataMutex = xSemaphoreCreateMutex();
  loadSettings();
  setenv("TZ", loadConfig().tz.c_str(), 1);  // the clock survives a restart, so show it before Wi-Fi is back
  tzset();
  if (!displaySPI.begin(PIN_TFT_SCK, -1, PIN_TFT_MOSI, -1)) {  // no MISO: keeps GPIO12 free on the CAM
    Serial.println("ERROR: display SPI could not start");
    while (true) delay(1000);
  }
  tft.initR(INITR_BLACKTAB);
  tft.setSPISpeed(TFT_SPI_HZ);
  tft.setRotation(TFT_ROTATION);
  tft.fillScreen(0);

  if (PIN_ENC_A >= 0) {
    pinMode(PIN_ENC_A, INPUT_PULLUP);
    pinMode(PIN_ENC_B, INPUT_PULLUP);
    pinMode(PIN_ENC_SW, INPUT_PULLUP);  // KY-040 boards often leave the SW pull-up unfitted
    encPrev = (digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_A), onEncoder, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_B), onEncoder, CHANGE);
  }
  voiceBegin(wakeAfter);  // before Wi-Fi: loading the speech model briefly needs nearly all the fast memory
  radioBegin();
  if (PIN_I2S_DOUT >= 0) {
    i2s.setPins(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DOUT);
    audioOn = i2s.begin(I2S_MODE_STD, synth::RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    if (audioOn) {
      xTaskCreatePinnedToCore(audioTask, "remi-audio", 4096, nullptr, 3, nullptr, 0);
    } else {
      Serial.println("WARNING: I2S speaker could not start; continuing silently");
      ui::notify("Speaker didn't start");  // shown on screen: on the CAM, serial TX goes to the red LED
    }
  }
  cameraBegin();
  backendBegin();
  remoteBegin();
  ui::begin();
}

void sendFrame() {  // only the parts that changed: a still page costs almost nothing
  static bool first = true;
  static uint16_t part[gfx::W * 8];
  gfx::Rect areas[24];
  int n = gfx::changes(areas, 24, first);
  first = false;
  if (!n) return;
  tft.startWrite();
  for (int i = 0; i < n; ++i) {
    const gfx::Rect &r = areas[i];
    tft.setAddrWindow(r.x, r.y, r.w, r.h);
    sentPixels += r.w * r.h;
    if (r.w == gfx::W) { tft.writePixels(gfx::fb + r.y * gfx::W, r.w * r.h); continue; }
    for (int y = 0; y < r.h;) {
      int rows = min(r.h - y, int(sizeof part / 2) / r.w);
      for (int k = 0; k < rows; ++k) memcpy(part + k * r.w, gfx::fb + (r.y + y + k) * gfx::W + r.x, r.w * 2);
      tft.writePixels(part, rows * r.w);
      y += rows;
    }
  }
  tft.endWrite();
}

void loop() {
  static uint32_t nextFrame = 0;
  uint32_t began = micros();
  pollInputs();
  ui::render();
  uint32_t drawn = micros();
  sendFrame();
  uint32_t sent = micros();
  drawUs += drawn - began; sendUs += sent - drawn;
  slowestFrame = max(slowestFrame, (sent - began) / 1000);
  ++frames;
  cameraIdle();
  keepSettings();
  reportHealth();
  uint32_t now = millis(), every = ui::lively() ? 16 : 33;  // about 60 fps while you use him, 30 while he waits
  if (int32_t(nextFrame - now) > 0) delay(nextFrame - now);
  nextFrame = max(now, nextFrame) + every;
}

#endif
