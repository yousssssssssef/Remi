// Host preview: runs the real device UI + synth with sample data and a scripted knob session.
// Writes raw frames (RGB24, 128x160 @ 30 fps), a WAV, and PPM stills for key screens.
//   see render.sh (C++17 for the UI, plus the vendored qrcode.c)
//   ./preview out_dir
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "app_data.h"
#include "gfx.h"
#include "synth.h"
#include "ui.h"

AppData data;
static uint32_t simMs = 0;
uint32_t nowMs() { return simMs; }
bool localTime(struct tm *out) {
  time_t base = 1795023720;  // 2026-11-18 19:42 UTC, shown as local time
  time_t t = base + simMs / 1000;
  gmtime_r(&t, out);
  return true;
}
bool cameraPreview(uint16_t *, int, int, int, int) { return false; }
void lockData() {}
void unlockData() {}
void playSfx(Sfx s, int arg) { synth::play(s, arg); }
void saveSettings() {}

#include "sample_backend.h"

static std::string out;
static FILE *video;
static std::vector<int16_t> audio;

static void writeScreen(FILE *f) {
  for (int i = 0; i < 128 * 160; ++i) {
    uint16_t c = gfx::fb[i];
    unsigned char px[3] = {uint8_t(((c >> 11) & 31) * 255 / 31), uint8_t(((c >> 5) & 63) * 255 / 63), uint8_t((c & 31) * 255 / 31)};
    fwrite(px, 1, 3, f);
  }
}
static void play(uint32_t ms) {
  static uint32_t frame = 0;
  for (uint32_t end = simMs + ms; simMs < end;) {
    simMs = uint32_t(++frame * 1000.0 / 30.0 + 0.5);
    finishPending();
    ui::render();
    writeScreen(video);
    std::vector<int16_t> chunk(size_t(frame * double(synth::RATE) / 30.0) - audio.size());
    synth::render(chunk.data(), int(chunk.size()));
    audio.insert(audio.end(), chunk.begin(), chunk.end());
  }
}
static void shot(const char *name) {
  static int n = 0;
  char file[16];
  snprintf(file, sizeof file, "/%02d-", ++n);
  FILE *f = fopen((out + file + name + ".ppm").c_str(), "wb");
  fprintf(f, "P6 128 160 255\n");
  writeScreen(f);
  fclose(f);
}
// One letter per knob event: < > turn, p press, b back, t/e talk starts/ends, + - volume. A dot waits another 700 ms.
static void knob(const char *keys, const char *picture = nullptr) {
  static const char KEYS[] = "<>pbte+-";
  for (; *keys; ++keys) {
    if (*keys != '.') ui::input(ui::Input(strchr(KEYS, *keys) - KEYS));
    play(*keys == '.' ? 700 : 480);
  }
  if (picture) shot(picture);
}

int main(int argc, char **argv) {
  if (argc < 2) return 1;
  out = argv[1];
  video = fopen((out + "/frames.rgb").c_str(), "wb");
  sampleData();
  data.voice = Voice::Idle;
  synth::setVolume(.85f);
  ui::begin();
  play(3000); shot("boot");
  play(4800); shot("home");
  knob("p.", "today"); knob("b");
  knob(">.", "cook"); knob("p.", "ideas"); knob("p..", "recipe"); knob("p.", "step"); knob("p>>..", "next-step");
  knob("t...", "listening"); knob("e...", "answering"); knob("b.");
  knob(">>>>>>>.", "bon-appetit"); knob("p....", "cooked");
  while (data.screenText[0] && !strstr(data.screenText, "Showing Cook.")) knob("b..");
  knob(">.", "kitchen"); knob("p.", "kitchen-list"); knob("p.", "food"); knob("p....", "used-up"); knob("b");
  knob(">.", "shopping"); knob("pp>p.", "ticking"); knob(">>>>>.", "put-away"); knob("p....", "put-away-done"); knob("b");
  knob(">.", "timers"); knob("p.", "timer-list"); knob("b>", "play"); knob("p.", "play-menu"); knob("p....", "feed-remi");
  knob("<<<<<<.>>>>>>.<<<......", "feed-remi-catching"); knob("b");
  knob(">p...", "pot-lid"); knob("tb"); knob(">p.", "dress-up"); knob("bb");
  knob(">.", "more"); knob("p>>>.", "more-list"); knob("+.", "volume"); knob("<<<p.p..", "finder"); knob("p...", "scan-result"); knob("bbb");
  ui::textInput(ui::TextKind::Add, "milk"); play(1600); shot("add-to-list"); knob("bb");
  ui::command("timer 4 pasta"); play(5200); shot("timer-ringing"); knob("p...");
  ui::command("home"); play(60000); shot("left-alone");
  snprintf(data.pairCode, sizeof data.pairCode, "482913");
  ui::command("open more"); play(600); knob(">>p.", "pairing");
  uint32_t END = simMs;
  fclose(video);
  FILE *w = fopen((out + "/audio.wav").c_str(), "wb");
  uint32_t bytes = uint32_t(audio.size() * 2), rate = synth::RATE, brate = rate * 2, riff = 36 + bytes, fmtLen = 16;
  uint16_t pcm = 1, ch = 1, align = 2, bits = 16;
  fwrite("RIFF", 1, 4, w); fwrite(&riff, 4, 1, w); fwrite("WAVEfmt ", 1, 8, w); fwrite(&fmtLen, 4, 1, w);
  fwrite(&pcm, 2, 1, w); fwrite(&ch, 2, 1, w); fwrite(&rate, 4, 1, w); fwrite(&brate, 4, 1, w);
  fwrite(&align, 2, 1, w); fwrite(&bits, 2, 1, w); fwrite("data", 1, 4, w); fwrite(&bytes, 4, 1, w);
  fwrite(audio.data(), 2, audio.size(), w);
  fclose(w);
  printf("frames written for %u ms, %zu audio samples\n", END, audio.size());
}
