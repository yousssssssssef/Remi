// ESP32-CAM camera (OV2640): a small live preview for the Scan viewfinder, and JPEG capture for the AI reader.
// The ESP32-S3 has no camera of its own: it gets the same pictures from an ESP32-CAM, over SPI wires (firmware/Remi_Cam_Wired)
// or Wi-Fi (firmware/Remi_Cam). REMI_CAM_WIRED in config.h chooses.
// On boards without a camera every call reports "no camera" and the Scan page uses photos from the phone.
#include <Arduino.h>
#include "app_data.h"
#include "camera.h"
#include "config.h"

#if REMI_BOARD == REMI_ESP32_CAM
#include "esp_camera.h"

namespace {
SemaphoreHandle_t lock;
enum class CamMode { Off, Preview, Jpeg } cam = CamMode::Off;
uint32_t lastPreviewMs = 0;

bool start(CamMode want) {  // AI Thinker pin map; XCLK is IO0, shared with the speaker's DIN
  if (cam == want) return true;
  if (cam != CamMode::Off) { esp_camera_deinit(); cam = CamMode::Off; }
  audioPause(true);
  camera_config_t c = {};
  c.pin_pwdn = 32; c.pin_reset = -1; c.pin_xclk = 0; c.pin_sccb_sda = 26; c.pin_sccb_scl = 27;
  c.pin_d7 = 35; c.pin_d6 = 34; c.pin_d5 = 39; c.pin_d4 = 36; c.pin_d3 = 21; c.pin_d2 = 19; c.pin_d1 = 18; c.pin_d0 = 5;
  c.pin_vsync = 25; c.pin_href = 23; c.pin_pclk = 22;
  c.xclk_freq_hz = 20000000;
  c.ledc_timer = LEDC_TIMER_1; c.ledc_channel = LEDC_CHANNEL_1;  // keep clear of anything else using LEDC 0
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;
  if (want == CamMode::Preview) { c.pixel_format = PIXFORMAT_RGB565; c.frame_size = FRAMESIZE_QQVGA; c.fb_count = 2; }
  else { c.pixel_format = PIXFORMAT_JPEG; c.frame_size = FRAMESIZE_SVGA; c.jpeg_quality = 12; c.fb_count = 1; }
  if (esp_camera_init(&c) != ESP_OK) { audioPause(false); return false; }
  cam = want;
  return true;
}

void stop() {
  if (cam == CamMode::Off) return;
  esp_camera_deinit();
  cam = CamMode::Off;
  audioPause(false);
}
}  // namespace

void cameraBegin() { lock = xSemaphoreCreateMutex(); data.hasCamera = true; }

// Called by the UI each frame while the viewfinder shows: center-crops the 160x120 frame into the region.
bool cameraPreview(uint16_t *fb, int x, int y, int w, int h) {
  if (!lock || xSemaphoreTake(lock, 0) != pdTRUE) return false;  // capture in progress: keep the last frame
  bool ok = start(CamMode::Preview);
  camera_fb_t *f = ok ? esp_camera_fb_get() : nullptr;
  if (f) {
    const uint8_t *src = f->buf;
    int ox = (int(f->width) - w) / 2, oy = (int(f->height) - h) / 2;
    for (int j = 0; j < h; ++j) {
      int sy = j + oy;
      if (sy < 0 || sy >= int(f->height)) continue;
      for (int i = 0; i < w; ++i) {
        int sx = i + ox;
        if (sx < 0 || sx >= int(f->width)) continue;
        const uint8_t *p = src + (sy * f->width + sx) * 2;
        fb[(y + j) * 128 + x + i] = uint16_t(p[0] << 8 | p[1]);  // sensor sends big-endian RGB565
      }
    }
    esp_camera_fb_return(f);
    lastPreviewMs = millis();
  }
  xSemaphoreGive(lock);
  return f != nullptr;
}

// Called from the backend task. Returns a heap (PSRAM) copy the caller frees with free().
bool cameraCaptureJpeg(uint8_t **out, size_t *len) {
  if (!lock) return false;
  xSemaphoreTake(lock, portMAX_DELAY);
  bool ok = start(CamMode::Jpeg);
  camera_fb_t *f = nullptr;
  if (ok) {
    for (int i = 0; i < 2; ++i) { f = esp_camera_fb_get(); if (i == 0 && f) { esp_camera_fb_return(f); f = nullptr; } }  // drop a stale frame
  }
  if (f) {
    *out = (uint8_t *)ps_malloc(f->len);
    if (*out) { memcpy(*out, f->buf, f->len); *len = f->len; }
    esp_camera_fb_return(f);
  }
  stop();
  xSemaphoreGive(lock);
  return f && *out;
}

// Turns the camera off once the viewfinder has been gone for a second, giving IO0 back to the speaker.
void cameraIdle() {
  if (!lock || cam != CamMode::Preview || millis() - lastPreviewMs < 1000) return;
  if (xSemaphoreTake(lock, 0) != pdTRUE) return;
  stop();
  xSemaphoreGive(lock);
}

#elif REMI_BOARD == REMI_ESP32_S3
#if REMI_CAM_WIRED
#include "driver/spi_slave.h"
#include "cam_link.h"
#else
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include "backend.h"
#endif

namespace {
constexpr int PW = 160, PH = 120;             // the CAM's preview: RGB565, big-endian
constexpr size_t PREVIEW_BYTES = PW * PH * 2, JPEG_MAX = 1024 * 1024;
SemaphoreHandle_t lock;                       // guards `shown` (and `address`)
uint8_t *shown, *incoming;
uint32_t previewAt = 0;
volatile uint32_t wantedAt = 0;

void showPreview() {
  xSemaphoreTake(lock, portMAX_DELAY);
  uint8_t *t = shown; shown = incoming; incoming = t;
  previewAt = millis();
  xSemaphoreGive(lock);
}

#if REMI_CAM_WIRED
constexpr int BUFFERS = 4;                    // room for a 10 ms hiccup at 10 MHz
SemaphoreHandle_t cable;                      // one request at a time
spi_slave_transaction_t slots[BUFFERS];
uint8_t requestId = 0;

void listen(spi_slave_transaction_t *t) {
  t->length = sizeof(CamPacket) * 8;
  t->trans_len = 0;
  spi_slave_queue_trans(SPI3_HOST, t, portMAX_DELAY);
}

// Sends one request and collects the answer into buf (or a new buffer when buf is null).
CamGot ask(char what, uint8_t *&buf, size_t cap, size_t &len, uint32_t patienceMs) {
  uint8_t id = ++requestId;
  spi_slave_transaction_t *t;
  while (spi_slave_get_trans_result(SPI3_HOST, &t, 0) == ESP_OK) listen(t);  // drop what is left of an older answer
  Serial2.write(uint8_t(what));
  Serial2.write(id);
  uint16_t next = 0;
  for (;;) {
    if (spi_slave_get_trans_result(SPI3_HOST, &t, pdMS_TO_TICKS(next ? 300 : patienceMs)) != ESP_OK) return CamGot::Broken;
    const CamPacket &p = *(const CamPacket *)t->rx_buffer;
    CamGot got = t->trans_len == sizeof(CamPacket) * 8 ? camCheck(p, id, next, len) : CamGot::Broken;
    if (got == CamGot::More || got == CamGot::Done) {
      if (p.total > cap) got = CamGot::Refused;
      else if (!next && !buf && p.total) buf = (uint8_t *)ps_malloc(p.total);
      if (got != CamGot::Refused && p.size) {
        if (!buf) got = CamGot::Refused;
        else memcpy(buf + size_t(next) * sizeof p.data, p.data, p.size);
      }
      len = p.total;
      ++next;
    }
    listen(t);
    if (got != CamGot::More && got != CamGot::Skip) return got;
  }
}

size_t fetch(char what, uint8_t *&buf, size_t cap) {
  xSemaphoreTake(cable, portMAX_DELAY);
  bool ours = !buf;
  size_t len = 0;
  CamGot got = ask(what, buf, cap, len, what == CAM_PHOTO ? 6000 : 1500);  // a photo waits for the camera to start and adjust
  for (int i = 0; i < 2 && got == CamGot::Broken; ++i) {
    Serial.printf("Camera: packet lost, asking again\n");
    delay(what == CAM_PHOTO ? 500 : 60);  // let the rest of the damaged answer pass
    if (ours) { free(buf); buf = nullptr; }
    got = ask(CAM_AGAIN, buf, cap, len, 1500);
  }
  xSemaphoreGive(cable);
  return got == CamGot::Done ? len : 0;
}

bool hello() {
  xSemaphoreTake(cable, portMAX_DELAY);
  uint8_t *none = nullptr;
  size_t len = 0;
  bool here = ask(CAM_HELLO, none, 0, len, 300) == CamGot::Done;
  xSemaphoreGive(cable);
  return here;
}

void task(void *) {
  int misses = 0;
  for (;;) {
    if (!data.hasCamera) {
      if (hello()) { misses = 0; lockData(); data.hasCamera = true; unlockData(); Serial.println("Wired camera found"); }
      else delay(2000);
      continue;
    }
    if (!wantedAt || millis() - wantedAt > 800) { delay(50); continue; }
    if (fetch(CAM_PREVIEW, incoming, PREVIEW_BYTES) == PREVIEW_BYTES) { misses = 0; showPreview(); delay(5); }
    else if (++misses >= 3) { lockData(); data.hasCamera = false; unlockData(); }  // unplugged: look for it again
    else delay(200);
  }
}

bool openLink() {
  cable = xSemaphoreCreateMutex();
  Serial2.begin(115200, SERIAL_8N1, -1, PIN_CAM_CMD);
  gpio_set_pull_mode(gpio_num_t(PIN_CAM_CS), GPIO_PULLUP_ONLY);  // quiet while the camera is off or starting
  spi_bus_config_t bus = {};
  bus.mosi_io_num = PIN_CAM_DATA; bus.miso_io_num = -1; bus.sclk_io_num = PIN_CAM_CLK; bus.quadwp_io_num = bus.quadhd_io_num = -1;
  bus.max_transfer_sz = sizeof(CamPacket);
  spi_slave_interface_config_t me = {};
  me.mode = 0; me.spics_io_num = PIN_CAM_CS; me.queue_size = BUFFERS;
  if (spi_slave_initialize(SPI3_HOST, &bus, &me, SPI_DMA_CH_AUTO) != ESP_OK) return false;
  for (auto &t : slots) {
    if (!(t.rx_buffer = heap_caps_calloc(1, sizeof(CamPacket), MALLOC_CAP_DMA))) return false;
    listen(&t);
  }
  return true;
}
#else
String address, camKey;

String camAddress() {
  xSemaphoreTake(lock, portMAX_DELAY);
  String a = address;
  xSemaphoreGive(lock);
  return a;
}

// GET http://<cam><path> into buf (or a new buffer when buf is null). Returns the byte count, 0 on failure.
size_t fetch(const char *path, uint8_t *&buf, size_t cap) {
  String a = camAddress();
  if (!a.length()) return 0;
  HTTPClient http;
  http.setConnectTimeout(1500);
  http.setTimeout(6000);
  if (!http.begin("http://" + a + path)) return 0;
  http.addHeader("X-Remi-Key", camKey);
  int code = http.GET(), size = http.getSize();
  size_t got = 0;
  if (code == 200 && size > 0 && size_t(size) <= cap) {
    if (!buf) buf = (uint8_t *)ps_malloc(size);
    if (buf) got = http.getStream().readBytes(buf, size);
    if (got != size_t(size)) got = 0;
  } else Serial.printf("Camera %s -> %d%s\n", path, code, code == 401 ? " (camera key doesn't match)" : "");
  http.end();
  return got;
}

void setCamera(const String &a) {
  xSemaphoreTake(lock, portMAX_DELAY);
  address = a;
  xSemaphoreGive(lock);
  lockData(); data.hasCamera = a.length() > 0; unlockData();
}

void task(void *) {
  int misses = 0;
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) { delay(1000); continue; }
    if (!camAddress().length()) {
      IPAddress ip = MDNS.queryHost("remi-cam", 2000);
      if (ip != IPAddress()) { misses = 0; setCamera(ip.toString()); Serial.println("Camera found at " + ip.toString()); }
      else delay(8000);
      continue;
    }
    if (!wantedAt || millis() - wantedAt > 800) { delay(50); continue; }
    if (fetch("/preview", incoming, PREVIEW_BYTES) == PREVIEW_BYTES) {
      misses = 0;
      showPreview();
    } else if (++misses >= 3) setCamera("");  // unplugged or moved: look for it again
    else delay(200);
  }
}

bool openLink() {
  camKey = loadConfig().camKey;
  return camKey.length() > 0;  // no camera set up: Scan uses phone photos
}
constexpr const char *CAM_PHOTO = "/capture";
#endif
}  // namespace

void cameraBegin() {
  if (!openLink()) return;
  lock = xSemaphoreCreateMutex();
  shown = (uint8_t *)ps_malloc(PREVIEW_BYTES);
  incoming = (uint8_t *)ps_malloc(PREVIEW_BYTES);
  if (shown && incoming) xTaskCreatePinnedToCore(task, "remi-cam", 8192, nullptr, 1, nullptr, 0);
}

bool cameraPreview(uint16_t *fb, int x, int y, int w, int h) {
  if (!data.hasCamera) return false;
  wantedAt = millis();
  if (xSemaphoreTake(lock, 0) != pdTRUE) return false;
  bool fresh = previewAt && millis() - previewAt < 3000;
  if (fresh)
    for (int j = 0; j < h; ++j)
      for (int i = 0; i < w; ++i) {
        const uint8_t *p = shown + ((j + (PH - h) / 2) * PW + i + (PW - w) / 2) * 2;
        fb[(y + j) * 128 + x + i] = uint16_t(p[0] << 8 | p[1]);
      }
  xSemaphoreGive(lock);
  return fresh;
}

bool cameraCaptureJpeg(uint8_t **out, size_t *len) {
  *out = nullptr;
  *len = lock ? fetch(CAM_PHOTO, *out, JPEG_MAX) : 0;
  if (*len) return true;
  free(*out);
  *out = nullptr;
  return false;
}

void cameraIdle() {}

#else
void cameraBegin() { data.hasCamera = false; }
bool cameraPreview(uint16_t *, int, int, int, int) { return false; }
bool cameraCaptureJpeg(uint8_t **, size_t *) { return false; }
void cameraIdle() {}
#endif
