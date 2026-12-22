// ESP32-CAM camera (OV2640): a small live preview for the Scan viewfinder, and JPEG capture for the AI reader.
// The ESP32-S3 has no camera of its own: it fetches the same pictures over Wi-Fi from an ESP32-CAM (firmware/Remi_Cam).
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
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include "backend.h"

namespace {
constexpr int PW = 160, PH = 120;             // the CAM's preview: RGB565, big-endian
constexpr size_t PREVIEW_BYTES = PW * PH * 2, JPEG_MAX = 1024 * 1024;
SemaphoreHandle_t lock;                       // guards `shown` and `address`
uint8_t *shown, *incoming;
uint32_t previewAt = 0;
volatile uint32_t wantedAt = 0;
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
      xSemaphoreTake(lock, portMAX_DELAY);
      uint8_t *t = shown; shown = incoming; incoming = t;
      previewAt = millis();
      xSemaphoreGive(lock);
    } else if (++misses >= 3) setCamera("");  // unplugged or moved: look for it again
    else delay(200);
  }
}
}  // namespace

void cameraBegin() {
  camKey = loadConfig().camKey;
  if (!camKey.length()) return;  // no camera set up: Scan uses phone photos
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
  *len = lock ? fetch("/capture", *out, JPEG_MAX) : 0;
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
