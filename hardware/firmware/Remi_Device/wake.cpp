#include "wake.h"
#include "config.h"

#if REMI_BOARD == REMI_ESP32_S3
#include <Arduino.h>
#include <ESP_SR.h>  // the library that makes arduino-cli upload the speech model with the sketch
#include <esp_mn_iface.h>
#include <esp_mn_models.h>
#include <esp_mn_speech_commands.h>
#include <freertos/stream_buffer.h>
#include <model_path.h>
#include "app_data.h"
#include "remote.h"
#include "ui.h"
#include "voice.h"

// ESP_SR.h's own recogniser (not used here) would pull in flite, 620 KB of dictionary. This stands in for it.
extern "C" char *flite_g2p(const char *, int) { return nullptr; }

namespace {

// When a phrase counts. Every phrase is always loaded, so near misses compete with each other instead of waking him.
enum When : uint8_t { WAKE, COOKING, RINGING, ASKED };  // ASKED: only while he listens without the internet
// `sounds` is `say` in the model's own alphabet, one letter per sound: a/ae b/oh c/uh d/ay e/aw f/eh g/ih i/eye j/the
// k/er l/ng m/ee n/ah o/oo p/ch q/j r/zh s/sh t/ow u/oy v/th w/uu h/h, capitals as written. It's worked out here
// because the library that does it (flite) takes 650 KB of flash.
struct Phrase { When when; const char *say, *sounds, *command; };
const Phrase PHRASES[] = {
    {WAKE, "hey remi", "hd RfMm", ""}, {WAKE, "hey remy", "hd RdMm", ""}, {WAKE, "hey raymie", "hd RmMm", ""}, {WAKE, "hi remi", "hi RfMm", ""}, {WAKE, "okay remi", "bKd RfMm", ""},
    {COOKING, "next step", "NfKST STfP", "next"}, {COOKING, "previous step", "PRmVmcS STfP", "previous"}, {COOKING, "start the timer", "STnRT jc TiMk", "steptimer"},
    {RINGING, "stop", "STnP", "stop"}, {RINGING, "stop the timer", "STnP jc TiMk", "stop"},
    {ASKED, "one minute timer", "WcN MgNcT TiMk", "timer 60"}, {ASKED, "two minute timer", "To MgNcT TiMk", "timer 120"}, {ASKED, "three minute timer", "vRm MgNcT TiMk", "timer 180"},
    {ASKED, "five minute timer", "FiV MgNcT TiMk", "timer 300"}, {ASKED, "eight minute timer", "dT MgNcT TiMk", "timer 480"}, {ASKED, "ten minute timer", "TfN MgNcT TiMk", "timer 600"},
    {ASKED, "fifteen minute timer", "FgFTmN MgNcT TiMk", "timer 900"}, {ASKED, "twenty minute timer", "TWfNTm MgNcT TiMk", "timer 1200"},
    {ASKED, "thirty minute timer", "vkTm MgNcT TiMk", "timer 1800"}, {ASKED, "forty five minute timer", "FeRTm FiV MgNcT TiMk", "timer 2700"}, {ASKED, "one hour timer", "WcN tk TiMk", "timer 3600"},
    {ASKED, "cancel all timers", "KaNScL eL TiMkZ", "cancel timers"},
    {ASKED, "go home", "Gb hbM", "home"}, {ASKED, "go back", "Gb BaK", "back"}, {ASKED, "open kitchen", "bPcN KgpcN", "open kitchen"}, {ASKED, "open shopping list", "bPcN snPgl LgST", "open shopping"},
    {ASKED, "open recipes", "bPcN RfScPmZ", "open cook"}, {ASKED, "open timers", "bPcN TiMkZ", "open timers"},
    {ASKED, "what can i cook", "WcT KaN i KwK", "ask 0"}, {ASKED, "what should i use first", "WcT swD i YoZ FkST", "ask 1"}, {ASKED, "what is on my list", "WcT gZ nN Mi LgST", "ask 2"},
    {ASKED, "what is planned today", "WcT gZ PLaND TcDd", "ask 3"},
    {ASKED, "play a game", "PLd c GdM", "play"}, {ASKED, "volume up", "VnLYoM cP", "louder"}, {ASKED, "volume down", "VnLYoM DtN", "quieter"},
};
constexpr int COUNT = sizeof PHRASES / sizeof PHRASES[0];
// The model's certainty for a clear "Hey Remi" across a room is only .15 to .45, because his name isn't a word it was taught.
// Speech that isn't one of the phrases mostly isn't reported at all, so the bar can be low; it's higher for words that count
// while nobody is talking to him.  shortcut: tuned with computer voices; tune with the "Heard" lines in the serial log
constexpr float WAKE_SURE = .13f, ASKED_SURE = .11f, COOKING_SURE = .3f;
float sureEnough(When w) { return w == WAKE ? WAKE_SURE : w == COOKING && !voiceListeningLocally() ? COOKING_SURE : ASKED_SURE; }

esp_mn_iface_t *net;
model_iface_data_t *state;
int chunk;
StreamBufferHandle_t sound;
volatile uint32_t workUs;

bool counts(When w) {
  switch (w) {
    case WAKE: return data.settings.wake && !ui::ringing() && !voiceListeningLocally();
    case COOKING: return voiceListeningLocally() || (data.settings.wake && ui::cooking());
    case RINGING: return ui::ringing();
    default: return voiceListeningLocally();
  }
}

void task(void *) {
  int16_t *pcm = (int16_t *)malloc(chunk * 2);
  bool deaf = false;
  for (;;) {
    size_t got = 0;
    while (got < size_t(chunk) * 2) got += xStreamBufferReceive(sound, (uint8_t *)pcm + got, chunk * 2 - got, portMAX_DELAY);
    Voice v = data.voice;
    // Gemini is listening or Remi is talking: his own words must not wake him.
    bool busy = !voiceListeningLocally() && v != Voice::Idle && v != Voice::Failed;
    if (busy || (!data.settings.wake && !voiceListeningLocally())) { deaf = true; continue; }
    if (deaf) { net->clean(state); deaf = false; }
    uint32_t t0 = micros();
    esp_mn_state_t s = net->detect(state, pcm);
    workUs = workUs + (micros() - t0);
    vTaskDelay(1);  // in steady noise he can fall behind: let the rest of this core breathe
    if (s == ESP_MN_STATE_DETECTING) continue;
    if (s == ESP_MN_STATE_DETECTED) {
      esp_mn_results_t *r = net->get_results(state);
      int id = r->num ? r->command_id[0] : -1;
      if (id >= 0 && id < COUNT) {
        const Phrase &p = PHRASES[id];
        bool use = r->prob[0] >= sureEnough(p.when) && counts(p.when);
        Serial.printf("Heard \"%s\" %.2f%s\n", p.say, r->prob[0], use ? "" : " (ignored)");
        if (p.when == WAKE && voiceListeningLocally()) voiceStillHere();
        else if (use && p.when == WAKE) voiceStart(true);
        else if (use) { voiceLocalDone(); remotePush('c', p.command); }
      }
    }
    net->clean(state);
  }
}

}  // namespace

bool wakeBegin() {
  srmodel_list_t *models = esp_srmodel_init("model");
  char *name = models ? esp_srmodel_filter(models, ESP_MN_PREFIX, ESP_MN_ENGLISH) : nullptr;
  if (!name) { Serial.println("WARNING: no speech model in flash: use Partition Scheme \"ESP SR 16M\" and upload over USB"); return false; }
  net = esp_mn_handle_from_name(name);
  state = net ? net->create(name, 5760) : nullptr;
  if (!state) { Serial.println("WARNING: the speech model could not start"); return false; }
  chunk = net->get_samp_chunksize(state);
  esp_mn_commands_alloc(net, state);
  for (int i = 0; i < COUNT; ++i) esp_mn_commands_phoneme_add(i, PHRASES[i].say, PHRASES[i].sounds);
  esp_mn_error_t *bad = esp_mn_commands_update();
  if (bad && bad->num) Serial.printf("WARNING: %d phrases were not accepted\n", bad->num);
  sound = xStreamBufferCreateWithCaps(16000 * 2, chunk * 2, MALLOC_CAP_SPIRAM);  // a second of patience
  if (!sound) return false;
  xTaskCreatePinnedToCore(task, "remi-wake", 8192, nullptr, 1, nullptr, 0);
  Serial.printf("Listening for \"Hey Remi\" with %s\n", name);
  return true;
}

// The model only runs while there is something to hear: a silent kitchen costs nothing. The moment before the sound is
// kept, so the first letter isn't lost.
void wakeFeed(const int16_t *pcm, int n, bool loud) {
  constexpr int BEFORE = 16000 * 4 / 10, AFTER_MS = 900;
  static int16_t *before = (int16_t *)ps_malloc(BEFORE * 2);
  static int at = 0, have = 0;
  static uint32_t openUntil = 0;
  if (!sound || !before) return;
  uint32_t now = millis();
  if (loud) {
    if (have) {
      int start = (at + BEFORE - have) % BEFORE, first = min(have, BEFORE - start);
      xStreamBufferSend(sound, before + start, first * 2, 0);
      xStreamBufferSend(sound, before, (have - first) * 2, 0);
      have = 0;
    }
    openUntil = now + AFTER_MS;
  }
  if (int32_t(openUntil - now) > 0) { xStreamBufferSend(sound, pcm, n * 2, 0); return; }
  for (int i = 0; i < n; ++i) { before[at] = pcm[i]; at = (at + 1) % BEFORE; }
  have = min(BEFORE, have + n);
}

unsigned wakeLoad() {
  static uint32_t last = 0;
  uint32_t now = millis();
  unsigned percent = now > last ? workUs / 10 / (now - last) : 0;
  last = now; workUs = 0;
  return percent;
}
#else
unsigned wakeLoad() { return 0; }
#endif
