#pragma once
// Pick the board Remi runs on. The ESP32-S3 is the full build: screen, knob, speaker, microphone and voice, with an
// ESP32-CAM (firmware/Remi_Cam_Wired) as its SPI camera. An ESP32-S3 target selects it by itself.
// DevKit is the older ESP32 build: screen, rotary encoder and speaker.
// The ESP32-CAM build keeps today's TFT wiring and has no free pins for the encoder or speaker,
// so it is navigated from the Serial Monitor instead (a = left, d = right, s = press, b = back, c = colour test, t = 10 s test tone).
#define REMI_DEVKIT 1
#define REMI_ESP32_CAM 2
#define REMI_ESP32_S3 3
#if __has_include(<sdkconfig.h>)
#include <sdkconfig.h>  // says which chip this is, whatever was included before
#endif
#ifndef REMI_BOARD
#ifdef CONFIG_IDF_TARGET_ESP32S3
#define REMI_BOARD REMI_ESP32_S3
#else
#define REMI_BOARD REMI_DEVKIT
#endif
#endif

#if REMI_BOARD == REMI_DEVKIT
// ESP32-WROOM-32 DevKit (30/38 pin) on a screw-terminal expansion board.
constexpr int8_t PIN_TFT_SCK = 18, PIN_TFT_MOSI = 23, PIN_TFT_CS = 5, PIN_TFT_DC = 4, PIN_TFT_RST = -1;  // RESET -> 3V3
constexpr int8_t PIN_ENC_A = 32, PIN_ENC_B = 33, PIN_ENC_SW = 25;   // KY-040 CLK, DT, SW
constexpr int8_t PIN_I2S_BCLK = 26, PIN_I2S_LRC = 27, PIN_I2S_DOUT = 22;  // MAX98357A BCLK, LRC, DIN
// Reserved for the microphone (INMP441, shares BCLK/LRC with the amp): SD -> GPIO35. Not used yet.
constexpr float SPEAKER_VOLUME = 0.6f;       // 0..1; MAX98357A GAIN pin floating = 9 dB
#define REMI_SPI_HOST VSPI
#elif REMI_BOARD == REMI_ESP32_CAM
constexpr int8_t PIN_TFT_SCK = 14, PIN_TFT_MOSI = 13, PIN_TFT_CS = 15, PIN_TFT_DC = 2, PIN_TFT_RST = -1;
constexpr int8_t PIN_ENC_A = -1, PIN_ENC_B = -1, PIN_ENC_SW = -1;
// Speaker on the CAM (MAX98357A): every other header pin is boot, PSRAM or upload, so audio takes
// U0T (serial TX: logs go to the red LED, keyboard input on U0R still works), IO4 (also drives the flash
// LED, which glows while audio runs: tape over it) and IO0 (the upload pin: free once booted; keep the
// IO0->GND jumper only for uploads). IO12 measured 0 V under I2S on the bench board, so it isn't used.
constexpr int8_t PIN_I2S_BCLK = 1, PIN_I2S_LRC = 4, PIN_I2S_DOUT = 0;
constexpr float SPEAKER_VOLUME = 0.4f;       // USB power through the MB: keep peaks low to avoid brownouts
#define REMI_SPI_HOST HSPI
#elif REMI_BOARD == REMI_ESP32_S3
// ESP32-S3 DevKitC-1 style board, N16R8 (44 pins). Every wire is on the left header (3V3 to GND), because on one
// breadboard only that side keeps a free hole per pin. Each part's pins sit next to each other. Don't use GPIO26-37
// (flash and PSRAM), 19/20 (USB) or 0/3/45/46 (boot). Spare: 14. Wiring: docs/s3-build.md.
constexpr int8_t PIN_MIC_SCK = 4, PIN_MIC_WS = 5, PIN_MIC_SD = 6;          // INMP441, on its own I2S port
constexpr int8_t PIN_I2S_LRC = 7, PIN_I2S_BCLK = 15, PIN_I2S_DOUT = 16;    // MAX98357A LRC, BCLK, DIN
constexpr int8_t PIN_ENC_A = 17, PIN_ENC_B = 18, PIN_ENC_SW = 8;           // KY-040 CLK, DT, SW
constexpr int8_t PIN_TFT_CS = 9, PIN_TFT_RST = 10, PIN_TFT_DC = 11, PIN_TFT_MOSI = 12, PIN_TFT_SCK = 13;  // CS, RESET, A0, SDA, SCK
constexpr float MIC_GAIN = 4.f;              // the bench-tested gain; raise it if the listening bars barely move
constexpr float SPEAKER_VOLUME = 0.5f;       // 0..1; loud peaks on USB power can brown out the board
// Wired camera (firmware/Remi_Cam_Wired) on the right header. 0 = the Wi-Fi camera (firmware/Remi_Cam) instead.
#define REMI_CAM_WIRED 1
constexpr int8_t PIN_CAM_CS = 41, PIN_CAM_CLK = 42, PIN_CAM_DATA = 2, PIN_CAM_CMD = 1;  // CAM IO15, IO14, IO2, U0R
#define REMI_SPI_HOST FSPI
#else
#error "Unknown REMI_BOARD"
#endif

constexpr uint8_t TFT_ROTATION = 0;          // picture upside down? Set 2
constexpr uint32_t TFT_SPI_HZ = 16000000;   // lower to 8 MHz if long jumpers give coloured noise
constexpr int ENC_STEPS_PER_DETENT = 4;      // KY-040: 4 quarter-steps per click (see HardwareExp rotary guide)
constexpr uint32_t TALK_HOLD_MS = 350;       // hold the knob this long to talk; let go to send
constexpr uint32_t REFRESH_EVERY_MS = 60000; // Home/list/ideas background sync
