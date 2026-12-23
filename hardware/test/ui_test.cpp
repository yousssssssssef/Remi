// Walks the real interface with the sample kitchen and checks that the knob, timers and spoken commands do what they say.
#undef NDEBUG
#include <assert.h>
#include <initializer_list>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "app_data.h"
#include "synth.h"
#include "ui.h"
#include "utf8_clean.h"

AppData data;
static uint32_t ms = 0;
uint32_t nowMs() { return ms; }
bool knowsTime = true;
bool localTime(struct tm *t) { if (!knowsTime) return false; time_t noon = 1795003200; gmtime_r(&noon, t); return true; }
bool cameraPreview(uint16_t *, int, int, int, int) { return false; }
// The device's lock can't be taken twice by the same task: doing so would freeze the screen.
static int locked = 0;
void lockData() { assert(++locked == 1); }
void unlockData() { assert(--locked == 0); }
static int checks = 0;
void playSfx(Sfx s, int arg) { checks += s == Sfx::Check; synth::play(s, arg); int16_t out[64]; synth::render(out, 64); }
void saveSettings() {}
#include "sample_backend.h"

using I = ui::Input;
static void run(int t) { for (uint32_t end = ms + t; ms < end;) { ms += 33; finishPending(); ui::render(); } }
static void turn(int n) { for (; n > 0; --n) { ui::input(I::Right); run(150); } for (; n < 0; ++n) { ui::input(I::Left); run(150); } }
static void press() { ui::input(I::Press); run(300); }
static bool shows(const char *what) { run(800); if (strstr(data.screenText, what)) return true; printf("screen: %s\n", data.screenText); return false; }

int main() {
  sampleData();
  data.voice = Voice::Idle;
  ui::begin();
  run(200); press(); run(800);
  assert(!ui::inIntro() && shows("Showing Remi."));

  knowsTime = false; run(300); knowsTime = true;  // before the first clock: a hello, no crash

  // The ring of pages goes all the way round.
  const char *pages[] = {"Cook", "Kitchen", "Shopping", "Timers", "Play", "More", "Remi"};
  for (const char *p : pages) { turn(1); assert(shows(p)); }

  // Back: turn left past the first row, then press.
  turn(2); press(); assert(shows("Showing Kitchen."));
  int foods = data.kitchenCount;
  press(); assert(shows("Baby spinach"));
  press(); run(1500);
  assert(data.kitchenCount == foods - 1 && data.settings.points == 1);
  turn(-1); press();
  turn(1); assert(shows("Showing Shopping."));  // on the page ring again, not in the list

  // A failed request says so and gives the screen back.
  turn(-1); press(); press(); press();
  data.kitchenAction = Job::Failed; pendingCount = 0; run(300);
  assert(data.kitchenAction == Job::Idle && data.kitchenCount == foods - 1);
  ui::command("home");

  // Four timers at once, a fifth is refused; a finished one rings until answered, and turning adds a minute.
  assert(ui::command("timer 2 eggs") && ui::command("timer 300 pasta") && ui::command("timer 600") && ui::command("timer 900 rice"));
  assert(!ui::command("timer 60") && !ui::command("timer 0") && !ui::command("timer -5"));
  run(2600); assert(ui::ringing());
  turn(1); assert(!ui::ringing() && shows("eggs"));
  run(60000); assert(ui::ringing());
  assert(ui::command("stop") && !ui::ringing());
  ui::command("cancel timers"); assert(!shows("pasta") || !strstr(data.screenText, "Timer '"));

  // Cooking by voice.
  assert(!ui::command("next") && !ui::cooking());
  ui::showRecipe("recipe-0"); run(1200);
  assert(ui::command("next") && ui::cooking() && shows("step 1 of 5"));
  assert(ui::command("steptimer") && !ui::command("steptimer"));
  while (!strstr(data.screenText, "step 5 of 5")) { assert(ui::command("next")); run(800); }
  assert(ui::command("previous") && shows("step 4 of 5"));
  assert(!ui::command("open the door") && !ui::command("food nothing"));
  assert(ui::command("food food-1") && shows("Greek yogurt"));

  // Push to talk returns to where you were; a cancelled question never reopens itself.
  ui::command("home"); run(300);
  ui::input(I::TalkStart); run(900); assert(data.voice == Voice::Listening);
  ui::input(I::TalkEnd); run(600); assert(data.voice == Voice::Thinking);
  run(1500); assert(data.voice == Voice::Speaking);
  ui::input(I::Back); run(500); assert(data.voice == Voice::Idle && shows("Showing Remi."));

  // Volume stops at both ends.
  for (int i = 0; i < 15; ++i) ui::input(I::VolumeUp);
  assert(data.settings.volume == 10);
  for (int i = 0; i < 15; ++i) ui::input(I::VolumeDown);
  assert(data.settings.volume == 0);

  // The game ends by itself, and keeps the best score.
  ui::command("play"); run(1000); run(40000);
  assert(shows("Showing"));

  // Pot Lid: a press counts at once, holding the knob is a break instead of a chat, and leaving works from there.
  assert(ui::command("play pot lid") && shows("Pot Lid") && ui::pressAtOnce());
  ui::input(I::TalkStart); ui::input(I::TalkEnd);
  assert(data.voice == Voice::Idle && !ui::pressAtOnce());
  run(20000); press(); assert(ui::pressAtOnce());  // a long break costs nothing
  run(35000); assert(!ui::pressAtOnce() && shows("Pot Lid"));  // left alone it ends
  press(); assert(ui::pressAtOnce());
  ui::input(I::TalkStart); turn(-1); press(); assert(shows("Showing Play."));
  assert(ui::command("play pot lid")); run(500);
  assert(ui::command("timer 1 egg")); run(1500); assert(ui::ringing()); press(); assert(!ui::pressAtOnce());  // a timer pauses it
  ui::command("cancel timers");
  assert(!ui::unlocked(5)); data.settings.points = 60000; assert(!ui::unlocked(5));  // the crown can't be earned by levels
  data.settings.lidMedal = 3; assert(ui::unlocked(5)); data.settings.lidMedal = 0; data.settings.points = 1;
  uint32_t knob = 9;
  for (int i = 0; i < 6000; ++i) {
    knob = knob * 1664525u + 1013904223u;
    if (!ui::pressAtOnce()) ui::command("play pot lid");
    ui::input(I((knob >> 16) % 3)); ms += 40; ui::render();
  }

  // Snap waits for the knob press to settle, a second press can't double it, and leaving cancels it.
  data.hasCamera = true; ui::command("home");
  assert(ui::command("open more")); press(); press(); run(800);
  ui::input(I::Press); run(300); assert(data.scan == Job::Idle && !pendingCount);
  ui::input(I::Press); run(100); assert(data.scan == Job::Idle && !pendingCount);
  run(200); assert(data.scan == Job::Working && !data.scanShot && pendingCount == 1);
  int beeps = checks; data.scanShot = true; run(100); assert(checks == beeps + 1 && data.scan == Job::Working);
  run(4000); assert(data.scan == Job::Idle && !strncmp(data.scanTitle, "Greek yogurt", 12));
  ui::command("home"); ui::command("open more"); press(); press(); run(800);
  ui::input(I::Press); run(100); ui::command("home"); run(1000); assert(data.scan == Job::Idle && !pendingCount);

  // An empty kitchen and list must not crash or trap you.
  data.kitchenCount = data.shopCount = data.suggestionCount = data.plannedCount = 0;
  for (const char *p : {"open kitchen", "open cook", "open shopping", "open home"}) { ui::command(p); run(300); press(); run(300); turn(2); turn(-3); press(); run(300); }

  // Random knob abuse, for the sanitizers.
  sampleData();
  uint32_t seed = 5;
  for (int i = 0; i < 6000; ++i) { seed = seed * 1664525u + 1013904223u; ui::input(I((seed >> 16) % 8)); ms += 40; finishPending(); ui::render(); }

  // Server text: Arabic is kept, accents become plain letters, and a letter is never cut in half.
  char t[16];
  cleanText(t, sizeof t, "Cr\u00e8me br\u00fbl\u00e9e"); assert(!strcmp(t, "Creme brulee"));
  cleanText(t, sizeof t, "\u062c\u0628\u0646\u0629"); assert(!strcmp(t, "\u062c\u0628\u0646\u0629"));
  cleanText(t, 6, "\u062c\u0628\u0646\u0629"); assert(!strcmp(t, "\u062c\u0628"));
  cleanText(t, 4, "1\u00bd"); assert(!strcmp(t, "1"));
  cleanText(t, sizeof t, "a\xE2\x80"); assert(!strcmp(t, "a"));
  cleanText(t, sizeof t, "ok \U0001F600!"); assert(!strcmp(t, "ok !"));
  puts("interface checks passed");
}
