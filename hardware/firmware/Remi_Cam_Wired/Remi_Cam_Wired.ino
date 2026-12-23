// Remi's camera on wires: an AI Thinker ESP32-CAM that sends pictures to the ESP32-S3 over SPI. No Wi-Fi.
// Wires: IO14 clock, IO2 data, IO15 select (camera to S3), U0R requests (S3 to camera), 5V and GND. IO13 drives the scan lights.
// U0R is also the upload pin: load this sketch before you wire the camera to Remi, or unplug that wire first.
// Build: AI Thinker ESP32-CAM. The packets are described in cam_link.h.
#include <WiFi.h>
#include "driver/spi_master.h"
#include "esp_camera.h"
#include "cam_link.h"

constexpr uint32_t SLEEP_AFTER_MS = 10000;
constexpr int LIGHT_PIN = 13, CLK_PIN = 14, DATA_PIN = 2, CS_PIN = 15;

enum class Mode { Off, Preview, Jpeg } mode = Mode::Off;
uint32_t usedAt = 0;
spi_device_handle_t spi;
CamPacket *packet;
camera_fb_t *held = nullptr;  // the last picture, kept so it can be sent again

void release() { if (held) esp_camera_fb_return(held); held = nullptr; }
void stop() { release(); if (mode != Mode::Off) esp_camera_deinit(); mode = Mode::Off; }

bool start(Mode want) {
  if (mode == want) return true;
  stop();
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

void take(Mode want) {
  release();
  if (!start(want)) return;
  if (want == Mode::Jpeg) {
    digitalWrite(LIGHT_PIN, HIGH);
    for (int i = 0; i < 4; ++i)  // let exposure settle on the scan lights
      if (camera_fb_t *f = esp_camera_fb_get()) esp_camera_fb_return(f);
  }
  held = esp_camera_fb_get();
  digitalWrite(LIGHT_PIN, LOW);
}

void send(uint8_t id, bool ok, const uint8_t *picture, size_t total) {
  for (uint16_t seq = 0, n = camPacketCount(total); seq < n; ++seq) {
    camFill(*packet, id, ok, picture, total, seq);
    spi_transaction_t t = {};
    t.length = sizeof(CamPacket) * 8;
    t.tx_buffer = packet;
    spi_device_polling_transmit(spi, &t);
    delayMicroseconds(100);  // Remi's side loads its next buffer
  }
}

void setup() {
  pinMode(LIGHT_PIN, OUTPUT);
  digitalWrite(LIGHT_PIN, LOW);
  WiFi.mode(WIFI_OFF);
  Serial.begin(115200);
  spi_bus_config_t bus = {};
  bus.mosi_io_num = DATA_PIN; bus.miso_io_num = -1; bus.sclk_io_num = CLK_PIN; bus.quadwp_io_num = bus.quadhd_io_num = -1;
  bus.max_transfer_sz = sizeof(CamPacket);
  spi_device_interface_config_t dev = {};
  dev.clock_speed_hz = CAM_SPI_HZ; dev.mode = 0; dev.spics_io_num = CS_PIN; dev.queue_size = 1; dev.cs_ena_pretrans = 2; dev.cs_ena_posttrans = 2;
  dev.flags = SPI_DEVICE_HALFDUPLEX;
  packet = (CamPacket *)heap_caps_calloc(1, sizeof(CamPacket), MALLOC_CAP_DMA);
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
  ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &spi));
  Serial.println("Wired camera ready");
}

void loop() {
  if (Serial.available() >= 2) {
    char what = char(Serial.peek());
    if (what != CAM_HELLO && what != CAM_PREVIEW && what != CAM_PHOTO && what != CAM_AGAIN) { Serial.read(); return; }  // noise from start-up
    Serial.read();
    uint8_t id = uint8_t(Serial.read());
    usedAt = millis();
    if (what == CAM_HELLO) { send(id, true, nullptr, 0); return; }
    if (what != CAM_AGAIN) take(what == CAM_PHOTO ? Mode::Jpeg : Mode::Preview);
    if (held) send(id, true, held->buf, held->len);
    else send(id, false, nullptr, 0);
    return;
  }
  if (mode != Mode::Off && millis() - usedAt > SLEEP_AFTER_MS) stop();
  delay(1);
}
