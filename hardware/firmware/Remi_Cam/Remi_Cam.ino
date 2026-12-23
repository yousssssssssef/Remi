// Remi's wireless camera: an AI Thinker ESP32-CAM that hands pictures to the ESP32-S3 over Wi-Fi.
//   GET /preview  160x120 RGB565, for the Scan viewfinder      GET /capture  1600x1200 JPEG, for reading
// Both need the header "X-Remi-Key: <CAM_KEY>". The device finds it as remi-cam.local.
// The camera runs only while it's being used. Traffic is plain HTTP: keep it on your home Wi-Fi.
// Scan lights: IO13 drives the transistor that switches both LEDs (docs/s3-build.md), on only while a photo is taken.
// Build: AI Thinker ESP32-CAM. Wi-Fi and key: secrets.h (copy secrets.example.h).
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
#include "esp_camera.h"
#include "secrets.h"

static_assert(sizeof(CAM_KEY) > 16, "Set CAM_KEY in secrets.h to at least 16 characters");
constexpr uint32_t SLEEP_AFTER_MS = 10000;
constexpr int LIGHT_PIN = 13;  // free because Remi doesn't use the SD card; not a boot pin

WebServer server(80);
enum class Mode { Off, Preview, Jpeg } mode = Mode::Off;
uint32_t usedAt = 0;

bool start(Mode want) {
  usedAt = millis();
  if (mode == want) return true;
  if (mode != Mode::Off) esp_camera_deinit();
  mode = Mode::Off;
  camera_config_t c = {};  // AI Thinker pin map
  c.pin_pwdn = 32; c.pin_reset = -1; c.pin_xclk = 0; c.pin_sccb_sda = 26; c.pin_sccb_scl = 27;
  c.pin_d7 = 35; c.pin_d6 = 34; c.pin_d5 = 39; c.pin_d4 = 36; c.pin_d3 = 21; c.pin_d2 = 19; c.pin_d1 = 18; c.pin_d0 = 5;
  c.pin_vsync = 25; c.pin_href = 23; c.pin_pclk = 22;
  c.xclk_freq_hz = 20000000;
  c.ledc_timer = LEDC_TIMER_0; c.ledc_channel = LEDC_CHANNEL_0;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;
  if (want == Mode::Preview) { c.pixel_format = PIXFORMAT_RGB565; c.frame_size = FRAMESIZE_QQVGA; c.fb_count = 2; }
  else { c.pixel_format = PIXFORMAT_JPEG; c.frame_size = FRAMESIZE_UXGA; c.jpeg_quality = 12; c.fb_count = 1; }
  if (esp_camera_init(&c) != ESP_OK) return false;
  mode = want;
  return true;
}

camera_fb_t *takePicture(Mode want) {
  if (!start(want)) return nullptr;
  if (want != Mode::Jpeg) return esp_camera_fb_get();
  digitalWrite(LIGHT_PIN, HIGH);
  for (int i = 0; i < 4; ++i)  // let exposure settle on the scan lights
    if (camera_fb_t *f = esp_camera_fb_get()) esp_camera_fb_return(f);
  camera_fb_t *f = esp_camera_fb_get();
  digitalWrite(LIGHT_PIN, LOW);
  return f;
}

void sendPicture(Mode want, const char *type) {
  if (server.header("X-Remi-Key") != CAM_KEY) { server.send(401, "text/plain", "Wrong camera key"); return; }
  camera_fb_t *f = takePicture(want);
  if (!f) { server.send(503, "text/plain", "The camera didn't start: check its ribbon cable"); return; }
  server.setContentLength(f->len);
  server.send(200, type, "");
  server.client().write(f->buf, f->len);
  esp_camera_fb_return(f);
}

void setup() {
  pinMode(LIGHT_PIN, OUTPUT);
  digitalWrite(LIGHT_PIN, LOW);
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("remi-cam");
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Joining Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print('.'); }
  MDNS.begin("remi-cam");
  Serial.printf("\nCamera ready at http://%s (remi-cam.local)\n", WiFi.localIP().toString().c_str());
  static const char *headers[] = {"X-Remi-Key"};
  server.collectHeaders(headers, 1);
  server.on("/preview", HTTP_GET, [] { sendPicture(Mode::Preview, "application/octet-stream"); });
  server.on("/capture", HTTP_GET, [] { sendPicture(Mode::Jpeg, "image/jpeg"); });
  server.begin();
}

void loop() {
  server.handleClient();
  if (mode != Mode::Off && millis() - usedAt > SLEEP_AFTER_MS) { esp_camera_deinit(); mode = Mode::Off; }
  delay(2);
}
