#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app_data.h"
#include "arabic.h"
#include "gfx.h"
#include "potlid.h"
#include "boot_frames.h"
#include "qrcode.h"
#include "remi.h"
#include "remi_assets.h"
#include "voice_text.h"

using namespace gfx;
using remi::Mood;

namespace ui {
namespace {

// ---------------- timing constants (ms) ----------------
constexpr uint32_t BOOT_MS = uint32_t(BOOT_FRAME_COUNT) * 1000 / BOOT_FPS;  // about 6 s, sound cues included
constexpr uint32_t UI_APPEAR_MS = 420, UI_APPEAR_AT = BOOT_MS - 140;
constexpr uint32_t PAGE_SLIDE_MS = 320, VIEW_MS = 230, TOAST_MS = 2600;
constexpr uint32_t REST_AFTER_MS = 45000;       // then Remi goes home and amuses himself
constexpr uint32_t RING_SOUND_MS = 180000;      // a finished timer plays this long, and stays on screen until you answer

// ---------------- places ----------------
enum Page { HOME, COOK, KITCHEN, SHOP, TIMERS, PLAY, MORE, PAGE_COUNT };
enum class View : uint8_t {
  Top,
  Today, Ideas, Kitchen, Food, Shop, Pick, Timers, TimerMenu, PlayMenu, Dress, More, Scan, Questions,  // lists
  Recipe, Steps, Finished, Working, Dial, Feed, Lid, Finder, Result, Answer, Connect, Volume, Update, About
};
constexpr bool isList(View v) { return v >= View::Today && v <= View::Questions; }

constexpr uint16_t NAVY = rgb(0x0B1030), GREY = rgb(0x6A6F92);
struct Theme { uint16_t bg, ink, accent; };
const Theme THEMES[PAGE_COUNT] = {{BG, INK, COBALT}, {PINK, WHITE, WHITE}, {COBALT, WHITE, LEMON}, {PAPER, INK, COBALT},
                                  {NAVY, WHITE, LEMON}, {BG, INK, PINK_TEXT}, {COBALT, WHITE, LEMON}};
const char *const PAGE_NAMES[PAGE_COUNT] = {"Remi", "Cook", "Kitchen", "Shopping", "Timers", "Play", "More"};

struct Tween {
  float from = 0, to = 0;
  uint32_t start = 0, dur = 1;
  float value(uint32_t now) const { return from + (to - from) * easeOut(float(now - start) / dur); }
  void retarget(float target, uint32_t now, uint32_t d) { from = value(now); to = target; start = now; dur = d; }
};

struct Place { View view; int sel; };
Place stack[6];
int depth = 0;
View view = View::Top;
int sel = 0;                 // -1 = the Back button in the header
int page = HOME;
Tween pagePos;               // unbounded, so the ring of pages turns the short way round
int pageTurns = 0;
uint32_t viewAt = 0, sheetAt = 0, focusAt = 0;
int viewDir = 1;
float selY = 0, scrollY = 0;

uint32_t bootMs = 0, lastFrameMs = 0, lastInputMs = 0;
bool intro = true, colorTest = false, resting = false, welcomed = false;
uint16_t bootFrame = 0;  // next frame to decode: frames only patch what changed, so they're applied in order
size_t bootCue = 0;
uint32_t refreshAsked = 0, anticAt = 0, turnsAt = 0, volumeUntil = 0;
int quickTurns = 0;

char toast[56] = "";
uint32_t toastStart = 0, toastUntil = 0;

int step = 0, stepPart = 0;
int foodSel = 0, timerSel = 0;
float dial = 5;
uint32_t dialAt = 0;
constexpr uint32_t SNAP_WAIT_MS = 500;  // pressing the knob shakes Remi: let him settle before the photo
uint32_t snapAt = 0;                    // when the photo is due, 0 = none
bool awaitingShot = false;              // the camera is taking it: beep when done
char answer[300] = "";
uint32_t answerAt = 0;

struct Timer { char label[28]; uint32_t end, total, left; bool on, paused; };
constexpr int MAX_TIMERS = 4;
Timer timers[MAX_TIMERS];
int ring = -1;               // the timer going off
uint32_t ringAt = 0, ringNext = 0;

struct Wait { Job *job = nullptr; const char *text = "", *good = "", *bad = ""; int points = 0, pops = 0; } waiting;

bool talking = false, talkActed = false;
uint32_t talkAt = 0, talkQuietAt = 0;
Voice talkState = Voice::Idle;
int talkTop = 0;

const char *const SCAN_MODES[] = {"Barcode", "Nutrition label", "Shopping list", "Receipt"};
const char *const SCAN_HINTS[] = {"Product facts, then add it", "Calories and macros", "Handwritten or printed", "Put away a whole shop"};
const Mask *const SCAN_ICONS[] = {&ICON_BARCODE, &ICON_LABEL, &ICON_LIST, &ICON_RECEIPT};
const char *const QUESTIONS[] = {"What can I cook?", "What should I use first?", "What's on my list?",
                                 "What's planned today?", "How am I doing today?"};
constexpr int QUESTION_COUNT = 5;
const char *const MEAL_NAMES[] = {"Breakfast", "Lunch", "Dinner", "Snack", "Meal"};
const char *const DAYS[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
const char *const MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

// Backend unit enums -> short labels ("PIECE" -> "pcs"); anything else is shown as-is.
const char *unitShort(const char *u) {
  static const char *const map[][2] = {{"PIECE", "pcs"}, {"GRAM", "g"}, {"KILOGRAM", "kg"}, {"LITER", "L"},
                                       {"MILLILITER", "ml"}, {"CUP", "cup"}, {"TABLESPOON", "tbsp"}, {"TEASPOON", "tsp"}};
  for (auto &m : map)
    if (!strcmp(u, m[0])) return m[1];
  return u;
}


uint8_t A(uint8_t base, uint8_t mul) { return uint8_t(base * mul / 255); }
int level() { return data.settings.points / POINTS_PER_LEVEL + 1; }
constexpr int CROWN = remi::OUTFITS - 1;  // won in Pot Lid, not by levels
int unlockedCount() { int n = 0; for (int i = 0; i < remi::OUTFITS; ++i) n += unlocked(i); return n; }
const Theme &theme() { return THEMES[page]; }
int checkedCount() { int n = 0; for (int i = 0; i < data.shopCount; ++i) n += data.shop[i].checked; return n; }

// ---------------- text in any language ----------------
bool wide(const char *s) { for (; *s; ++s) if (uint8_t(*s) >= 0x80) return true; return false; }

// One line, cut or (when `since` is set) slowly scrolled to fit. Arabic is joined, reordered and right-aligned.
void label(const Font &f, int x, int y, int maxW, const char *s, uint16_t c, uint8_t a, uint32_t since = 0) {
  if (wide(s)) {
    static char l[1][voice::LINE_BYTES];
    bool rtl;
    if (voice::visualLines(s, maxW, 12, l, 1, rtl)) voice::unicodeText(rtl ? x + maxW : x, y, l[0], c, rtl, 12, a);
    return;
  }
  int w = textWidth(f, s);
  if (w <= maxW) { text(f, x, y, s, c, a); return; }
  if (!since) { textFit(f, x, y, maxW, s, c, a); return; }
  // Focused rows scroll their full name: wait, glide, wait, start again.
  uint32_t t = nowMs() - since, glide = uint32_t(w - maxW) * 32, loop = 1100 + glide + 1300;
  t %= loop;
  int off = t < 1100 ? 0 : t < 1100 + glide ? int((t - 1100) / 32) : w - maxW;
  setClip(x, 0, x + maxW, H);
  text(f, x - off, y, s, c, a);
  setClip(0, 27, W, H);
}

// Paragraphs: wrapped once, then drawn from the cache every frame.
constexpr int MAX_LINES = 48;
char (*lines)[voice::LINE_BYTES] = nullptr;
int lineCount = 0;
bool linesRtl = false, linesWide = false;
uint32_t linesKey = 0;

int layout(const char *s, int maxW) {
  uint32_t key = 2166136261u ^ uint32_t(maxW);
  for (const char *p = s; *p; ++p) key = (key ^ uint8_t(*p)) * 16777619u;
  if (key == linesKey && lines) return lineCount;
  if (!lines) lines = (char (*)[voice::LINE_BYTES])malloc(MAX_LINES * voice::LINE_BYTES);
  if (!lines) return 0;
  linesKey = key;
  linesRtl = false;
  linesWide = wide(s);
  if (linesWide) return lineCount = voice::visualLines(s, maxW, 16, lines, MAX_LINES, linesRtl);
  static int st[MAX_LINES], ln[MAX_LINES];
  lineCount = wrap(FONT_READ, s, maxW, st, ln, MAX_LINES);
  if (lineCount > MAX_LINES) lineCount = MAX_LINES;
  for (int i = 0; i < lineCount; ++i) snprintf(lines[i], voice::LINE_BYTES, "%.*s", ln[i], s + st[i]);
  return lineCount;
}
void drawLine(int i, int x, int maxW, int y, uint16_t c, uint8_t a) {
  if (!lines || i < 0 || i >= lineCount) return;
  if (linesWide) voice::unicodeText(linesRtl ? x + maxW : x, y, lines[i], c, linesRtl, 16, a);
  else text(FONT_READ, x, y, lines[i], c, a);
}

// A short title over up to maxLines lines. Returns the lines used.
int heading(const Font &f, int x, int y, int maxW, int lineH, int maxLines, const char *s, uint16_t c, uint8_t a, bool centre = false) {
  if (wide(s)) {
    static char l[3][voice::LINE_BYTES];
    bool rtl;
    int n = voice::visualLines(s, maxW, 16, l, maxLines < 3 ? maxLines : 3, rtl);
    for (int i = 0; i < n; ++i) {
      int w = voice::unicodeWidth(l[i], 16);
      voice::unicodeText(centre ? x + (maxW - w) / 2 : rtl ? x + maxW - w : x, y + i * lineH, l[i], c, false, 16, a);
    }
    return n;
  }
  int st[4], ln[4], n = wrap(f, s, maxW, st, ln, 4);
  for (int i = 0; i < n && i < maxLines; ++i) {
    char l[84];
    snprintf(l, sizeof l, "%.*s%s", ln[i], s + st[i], i == maxLines - 1 && n > maxLines ? "..." : "");
    if (centre) textCentered(f, x + maxW / 2, y + i * lineH, l, c, a);
    else textFit(f, x, y + i * lineH, maxW, l, c, a);
  }
  return n < maxLines ? n : maxLines;
}

// ---------------- moving around ----------------
void enter(View v, int s, int dir) {
  uint32_t now = nowMs();
  if ((view == View::Top) != (v == View::Top)) sheetAt = now;
  view = v; sel = s; viewAt = focusAt = now; viewDir = dir;
  selY = float(s < 0 ? 0 : s);
  scrollY = -1;  // set on the first frame, without gliding
}
void open(View v, int s = 0) {
  if (depth < 6) stack[depth++] = {view, sel};
  enter(v, s, 1);
}
void pop(int n = 1) {
  Place p = {View::Top, 0};
  while (n-- > 0 && depth > 0) p = stack[--depth];
  if (p.view == View::Top) depth = 0;
  enter(p.view, p.sel < 0 ? 0 : p.sel, -1);
}
void toTop() { if (view != View::Top) { depth = 0; enter(View::Top, 0, -1); } }

void showPage(int p, int dir) {  // dir: which way round the ring; 0 = the short way
  uint32_t now = nowMs();
  int d = p - page;
  if (!dir) { if (d > PAGE_COUNT / 2) d -= PAGE_COUNT; if (d < -PAGE_COUNT / 2) d += PAGE_COUNT; }
  else d = dir;
  page = p;
  pageTurns += d;
  pagePos.retarget(float(pageTurns), now, PAGE_SLIDE_MS + 60 * (abs(d) > 1));
}
void jump(int p) { toTop(); showPage(p, 0); }

void showToast(const char *msg) {
  snprintf(toast, sizeof toast, "%s", msg);
  toastStart = nowMs();
  toastUntil = toastStart + TOAST_MS;
}

void award(int points) {
  if (!points) return;
  int before = level();
  data.settings.points = uint16_t(fminf(60000, float(data.settings.points + points)));
  saveSettings();
  remi::feel(Mood::Happy, 1500);
  remi::hop();
  if (level() > before) {
    playSfx(Sfx::LevelUp);
    char b[56];
    if (before < CROWN) snprintf(b, sizeof b, "Level %d! New outfit", level());
    else snprintf(b, sizeof b, "Level %d!", level());
    showToast(b);
    toastUntil += 1200;
    remi::feel(Mood::Love, 2600);
  }
}

void wait(Job *job, const char *text, const char *good, const char *bad, int points, int pops) {
  waiting.job = job; waiting.text = text; waiting.good = good; waiting.bad = bad; waiting.points = points; waiting.pops = pops;
  open(View::Working);
}

void openRecipe(const char *id) {
  lockData();
  snprintf(data.recipeId, sizeof data.recipeId, "%s", id);
  unlockData();
  if (page != COOK) jump(COOK);
  if (view == View::Recipe || view == View::Steps || view == View::Finished) toTop();
  open(View::Recipe);
  backendRequest(Request::LoadRecipe);
}

void setVolumeLevel(int v) {
  data.settings.volume = uint8_t(v < 0 ? 0 : v > 10 ? 10 : v);
  saveSettings();
  playSfx(Sfx::Dial, data.settings.volume);
  volumeUntil = nowMs() + 1400;
}

// ---------------- timers ----------------
int timerCount() { int n = 0; for (auto &t : timers) n += t.on; return n; }
int timerAt(int row) { for (int i = 0; i < MAX_TIMERS; ++i) if (timers[i].on && row-- == 0) return i; return -1; }
uint32_t timerLeft(const Timer &t, uint32_t now) { return t.paused ? t.left : int32_t(t.end - now) > 0 ? t.end - now : 0; }
int nextTimer(uint32_t now) {
  int best = -1;
  for (int i = 0; i < MAX_TIMERS; ++i)
    if (timers[i].on && !timers[i].paused && (best < 0 || timerLeft(timers[i], now) < timerLeft(timers[best], now))) best = i;
  return best;
}
bool startTimer(uint32_t seconds, const char *name) {
  if (!seconds) return false;
  if (seconds > 86400) seconds = 86400;
  for (auto &t : timers) {
    if (t.on) continue;
    uint32_t now = nowMs();
    t.on = true; t.paused = false;
    t.total = seconds * 1000; t.end = now + t.total;
    if (name && *name) snprintf(t.label, sizeof t.label, "%s", name);
    else if (seconds % 60) snprintf(t.label, sizeof t.label, "%u sec timer", unsigned(seconds));
    else snprintf(t.label, sizeof t.label, "%u min timer", unsigned(seconds / 60));
    playSfx(Sfx::TimerStart);
    remi::feel(Mood::Wink, 900);
    return true;
  }
  showToast("Four timers is my limit");
  playSfx(Sfx::Error);
  return false;
}
void stopRinging(uint32_t addMs) {
  if (ring < 0) return;
  uint32_t now = nowMs();
  if (addMs) { timers[ring].end = now + addMs; timers[ring].total = addMs; playSfx(Sfx::TimerStart); }
  else { timers[ring].on = false; playSfx(Sfx::Success); remi::feel(Mood::Happy, 1200); }
  ring = -1;
}
void clock(char *b, size_t n, uint32_t ms) {
  unsigned s = (ms + 999) / 1000;
  if (s >= 3600) snprintf(b, n, "%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);
  else snprintf(b, n, "%u:%02u", s / 60, s % 60);
}

// ---------------- intro ----------------
void decodeBootFrame(uint16_t frame) {
  uint32_t o = BOOT_OFFSETS[frame], end = BOOT_OFFSETS[frame + 1], px = 0;
  while (o + 1 < end && px < uint32_t(W * H)) {
    uint8_t run = BOOT_DATA[o], idx = BOOT_DATA[o + 1];
    if (px + run > uint32_t(W * H)) return;  // corrupt data: stop rather than overrun
    if (idx != BOOT_SKIP) {
      uint16_t c = BOOT_PALETTE[idx];
      for (uint8_t i = 0; i < run; ++i) fb[px + i] = c;
    }
    px += run;
    o += 2;
  }
}

void drawColorTest() {
  static const uint32_t SW[] = {0xF8E45C, 0xF5D33F, 0xF2C230, 0xEDB61E, 0xE8A916, 0xFFD23F};
  static const char *const NAMES[] = {"F8E45C app", "F5D33F", "F2C230 now", "EDB61E", "E8A916", "FFD23F"};
  for (int i = 0; i < 6; ++i) {
    int y = i * 26 + 3;
    fillRect(0, y - 3, W, 26, rgb(SW[i]));
    fillRoundRect(6, y + 2, 20, 16, 5, WHITE);
    text(FONT_LABEL, 34, y + 14, NAMES[i], COBALT);
    drawMask(AVATAR_OPEN, 98, y - 1, COBALT);
  }
}


// ---------------- small parts ----------------
void pill(int cx, int y, const char *s, uint16_t bg, uint16_t fg, uint8_t a, const Font &f = FONT_LABEL) {
  int w = textWidth(f, s) + 18;
  fillRoundRect(cx - w / 2, y, w, 19, 9, bg, a);
  textCentered(f, cx, y + 13, s, fg, a);
}
void medal(float x, float y, int kind, float s, uint8_t a) {  // 1 bronze, 2 silver, 3 gold
  static const uint16_t C[] = {rgb(0xC9793B), rgb(0xD5DBEA), LEMON};
  for (int i = -1; i <= 1; i += 2) line(x + i * 2 * s, y + 4 * s, x + i * 5 * s, y + 13 * s, 2.4f * s, PINK, a);
  fillCircle(x, y, 8.6f * s, INK, a);
  fillCircle(x, y, 7.2f * s, C[kind - 1], a);
  drawMask(ICON_HEART, int(roundf(x - 5.5f)), int(roundf(y - 5)), WHITE, a);
}
void dots(int y, uint32_t now, uint16_t c, uint8_t a) {
  for (int i = 0; i < 3; ++i) {
    float lift = fmaxf(0, sinf(now / 150.f - i * .7f));
    fillCircle(54 + i * 10, y - 5 * lift, 3.2f, c, a);
  }
}
void expiryLabel(char *buf, size_t n, int days) {
  if (days == NO_EXPIRY) *buf = 0;
  else if (days < 0) snprintf(buf, n, "past date");
  else if (days == 0) snprintf(buf, n, "today");
  else snprintf(buf, n, days == 1 ? "%d day" : "%d days", days);
}
void food(int kind, float x, float y, float scale, float angle, uint8_t a) {
  // Same hand as Remi: a cobalt outline that stays bold however small it is. Points are pixels at scale 1.
  constexpr uint16_t ORANGE = rgb(0xF58220), GREEN = rgb(0x2E9E4F);
  float co = cosf(angle) * scale, si = sinf(angle) * scale;
  for (int pass = 0; pass < 2; ++pass) {
    auto part = [&](float x0, float y0, float x1, float y1, float r, uint16_t c) {
      line(x + x0 * co - y0 * si, y + x0 * si + y0 * co, x + x1 * co - y1 * si, y + x1 * si + y1 * co,
           r * scale + (pass ? 0 : 1.1f), pass ? c : COBALT, a);
    };
    switch (kind % 4) {
      case 0:  // carrot
        part(0, -5, -4, -10, 1.2f, GREEN); part(0, -5, 0, -11, 1.2f, GREEN); part(0, -5, 4, -10, 1.2f, GREEN);
        part(-1.5f, -3, 1.5f, -3, 3.4f, ORANGE); part(0, 0, 0, 3, 3.2f, ORANGE); part(0, 4, 0, 6, 2.1f, ORANGE); part(0, 7, 0, 9, 1, ORANGE);
        break;
      case 1:  // basil
        part(0, 9, 0, -1, .9f, GREEN); part(-5, 0, -2.5f, 2.5f, 3, GREEN); part(5, 0, 2.5f, 2.5f, 3, GREEN); part(0, -7, 0, -3, 3.4f, GREEN);
        break;
      case 2:  // tomato
        part(-2, 2, 2, 2, 6.6f, PINK); part(-3.5f, -5, 3.5f, -5, .9f, GREEN); part(0, -5, 0, -8, .9f, GREEN);
        break;
      default:  // lemon
        part(-7, 1, 7, 1, 1.6f, LEMON); part(-2.5f, 1, 2.5f, 1, 5.6f, LEMON); part(4, -6, 6.5f, -7.5f, 1.6f, GREEN);
    }
    if (pass && scale > .7f && kind % 4 != 1) {  // a glint
      float gx = kind % 4 ? -4.f : -1.6f, gy = kind % 4 ? -.8f : -2.6f;
      fillCircle(x + gx * co - gy * si, y + gx * si + gy * co, 1.1f * scale, WHITE, A(230, a));
    }
  }
}

// Bottom of every page: where you are on the ring.
void pageDots(uint16_t c, uint8_t a) {
  float pos = pagePos.value(nowMs());
  pos -= PAGE_COUNT * floorf(pos / PAGE_COUNT);
  float x = 64 - (PAGE_COUNT * 9 + 8) / 2.f;
  for (int i = 0; i < PAGE_COUNT; ++i) {
    float d = fabsf(pos - i);
    if (d > PAGE_COUNT / 2.f) d = PAGE_COUNT - d;
    float on = clamp01(1 - d), w = 5 + 8 * on;
    fillRoundRect(int(x), 153, int(w), 4, 2, c, A(uint8_t(90 + 165 * on), a));
    x += w + 4;
  }
}

// ---------------- the seven pages ----------------
bool isNight() { struct tm t; return localTime(&t) && (t.tm_hour >= 22 || t.tm_hour < 6); }

int insights(char out[][72], int max) {
  int n = 0;
  if (data.link == Link::Setup && n < max) snprintf(out[n++], 72, "Set me up in More");
  else if (data.pairCode[0] && n < max) snprintf(out[n++], 72, "Pair code: %s", data.pairCode);
  else if (data.fromCache && n < max) snprintf(out[n++], 72, "Offline, but I remember");
  for (int i = 0, k = 0; i < data.kitchenCount && k < 2 && n < max && data.kitchen[i].daysLeft <= 2; ++i, ++k)
    snprintf(out[n++], 72, "Use up: %s", data.kitchen[i].name);
  if (data.plannedCount && n < max) snprintf(out[n++], 72, "%s: %s", MEAL_NAMES[data.planned[0].mealType < 5 ? data.planned[0].mealType : 4], data.planned[0].name);
  if (data.suggestionCount && n < max) snprintf(out[n++], 72, "How about %s?", data.suggestions[0].name);
  if (data.voice != Voice::Off && n < max) snprintf(out[n++], 72, "Hold the knob to talk");
  if (n < max) snprintf(out[n++], 72, "Turn me!");
  return n;
}

void homePage(uint8_t a, uint32_t now, const Theme &t) {
  struct tm tm;
  bool have = localTime(&tm);
  char buf[72];
  bool night = isNight();
  if (have) {
    snprintf(buf, sizeof buf, "%02d:%02d", tm.tm_hour, tm.tm_min);
    textCentered(FONT_TIME, 64, 39, buf, night ? WHITE : t.accent, a);
  } else textCentered(FONT_BIG, 64, 36, "Hi, I'm Remi", t.accent, a);  // no fake clock before he knows the time
  // Under the clock: the date first, then one useful thought at a time.
  static char out[7][72];
  int n = insights(out, 6);
  uint32_t t0 = now - (lastInputMs < now ? lastInputMs : now), k = t0 / 4600;
  float ph = float(t0 % 4600) / 4600;
  uint8_t ta = A(uint8_t(255 * clamp01(fminf(ph / .06f, (1 - ph) / .06f))), a);
  const char *msg = buf;
  if (k % (n + 1) == 0 || (night && resting)) {
    if (have) snprintf(buf, sizeof buf, "%s %d %s", DAYS[tm.tm_wday], tm.tm_mday, MONTHS[tm.tm_mon]);
    else snprintf(buf, sizeof buf, data.link == Link::Setup ? "Let's get set up" : "Setting the clock...");
  } else msg = out[(k - 1) % (n + 1) % n];
  int next = nextTimer(now);
  if (next >= 0) {  // a running timer is the most useful thought there is
    char left[12];
    clock(left, sizeof left, timerLeft(timers[next], now));
    snprintf(buf, sizeof buf, "%s  %s", timers[next].label, left);
    msg = buf; ta = a;
  }
  int w = wide(msg) ? 116 : textWidth(FONT_LABEL, msg);
  label(FONT_LABEL, w < 116 ? 64 - w / 2 : 6, 54, 116, msg, night ? PALE_LEMON : INK, ta);
  if (night && resting)
    for (int i = 0; i < 3; ++i) {
      float z = fmodf(now / 2400.f + i / 3.f, 1.f);
      text(FONT_TITLE, int(98 + 9 * z + 3 * sinf(z * 9)), int(92 - z * 30), "z", WHITE, uint8_t(a * (1 - z)));
    }
}

void cookPage(uint8_t a, uint32_t now, const Theme &t) {
  char buf[48];
  text(FONT_BIG, 9, 25, "Cook", t.ink, a);
  if (!data.suggestionsLoaded || !data.suggestionCount) {
    heading(FONT_READ, 9, 43, 110, 15, 2, !data.suggestionsLoaded ? data.link == Link::Online ? "Finding ideas..." : "I need Wi-Fi for new ideas" : "Add food and I'll find ideas", t.ink, a);
  } else {
    const Suggestion &s = data.suggestions[0];
    int n = heading(FONT_READ, 9, 43, 110, 15, 2, s.name, t.ink, a);
    snprintf(buf, sizeof buf, "%d min \x7f %d of %d ready", s.minutes, s.have, s.need);
    text(FONT_SMALL, 9, 42 + n * 15, buf, t.ink, A(220, a));
  }
  for (int i = 0; i < 3; ++i) {  // foods hop into the pot
    float p = fmodf(now / 2100.f + i / 3.f, 1.f);
    if (p > .8f) continue;
    float q = p / .8f;
    food(i, 6 + 22 * q, 116 - 46 * sinf(3.1416f * (.15f + q * .7f)) + 16 * q, .8f, q * 5, A(uint8_t(255 * fminf(1, q * 6)), a));
  }
  fillRoundRect(11, 122, 34, 24, 7, COBALT, a);
  fillRoundRect(7, 119, 42, 6, 3, INK, a);
  fillRoundRect(16, 128, 4, 11, 2, WHITE, A(120, a));
}

void kitchenPage(uint8_t a, uint32_t now, const Theme &t) {
  char buf[32];
  text(FONT_BIG, 9, 25, "Kitchen", t.ink, a);
  if (!data.kitchenLoaded) text(FONT_READ, 9, 44, data.link == Link::Online ? "Checking shelves..." : "Not loaded yet", t.ink, a);
  else {
    snprintf(buf, sizeof buf, "%d", data.kitchenCount);
    int w = text(FONT_FIGURE, 9, 54, buf, t.accent, a);
    text(FONT_READ, 14 + w, 54, data.kitchenCount == 1 ? "food" : "foods", t.ink, a);
    if (data.useFirst > 0) {
      snprintf(buf, sizeof buf, "%d to use first", data.useFirst);
      int pw = textWidth(FONT_SMALL, buf) + 14;
      fillRoundRect(8, 60, pw, 14, 7, PINK, a);
      text(FONT_SMALL, 15, 70, buf, WHITE, a);
    } else text(FONT_SMALL, 9, 70, data.kitchenCount ? "Everything's fresh" : "Empty for now", t.ink, A(210, a));
  }
  fillRoundRect(84, 84, 38, 64, 7, WHITE, a);          // his fridge, with the door light and food inside
  fillRoundRect(87, 104, 32, 41, 4, PALE_LEMON, a);
  fillRect(84, 100, 38, 2, COBALT, a);
  fillRoundRect(89, 89, 3, 8, 1, COBALT, a);
  fillRect(87, 124, 32, 1, COBALT, A(120, a));
  for (int i = 0; i < 4; ++i) {
    float j = sinf(now / 300.f + i * 1.9f);
    food(i, 95 + (i % 2) * 16, 114 + (i / 2) * 21 - fmaxf(0, j) * 2, .66f, j * .12f, a);
  }
}

void shopPage(uint8_t a, uint32_t now, const Theme &t) {
  char buf[40];
  text(FONT_BIG, 9, 25, "To buy", t.ink, a);
  if (!data.shopLoaded) text(FONT_READ, 9, 44, data.link == Link::Online ? "Fetching your list" : "Not loaded yet", t.ink, a);
  else if (!data.shopCount) { text(FONT_READ, 9, 44, "Nothing to buy", t.ink, a); text(FONT_SMALL, 9, 59, "Tell me what you need", t.ink, A(200, a)); }
  else {
    snprintf(buf, sizeof buf, "%d", data.shopCount);
    int w = text(FONT_FIGURE, 9, 54, buf, t.accent, a);
    text(FONT_READ, 14 + w, 54, data.shopCount == 1 ? "thing" : "things", t.ink, a);
    label(FONT_SMALL, 9, 69, 110, data.shop[0].name, t.ink, A(190, a));
  }
  for (int i = 0; i < 3; ++i) {  // groceries peek out of the bag
    float up = fmaxf(0, sinf(now / 420.f + i * 2.1f));
    food((i + 2) % 4, 14 + i * 12, 115 - up * 7, .8f, sinf(now / 500.f + i) * .15f, a);
  }
  fillRoundRect(7, 116, 40, 32, 5, PINK, a);
  gfx::arc(27, 126, 9, 2.5f, .25f, .5f, WHITE, a);
}

void timersPage(uint8_t a, uint32_t now, const Theme &t) {
  char buf[16];
  text(FONT_BIG, 9, 25, "Timers", t.ink, a);
  int i = nextTimer(now), n = timerCount();
  gfx::arc(64, 106, 45, 5, 0, 1, WHITE, A(38, a));
  if (i < 0) { text(FONT_READ, 9, 42, n ? "Paused" : "Turn, press, done", t.ink, A(220, a)); return; }
  uint32_t left = timerLeft(timers[i], now);
  clock(buf, sizeof buf, left);
  int w = text(FONT_BIG, 9, 47, buf, t.accent, a);
  label(FONT_SMALL, 16 + w, 45, 106 - w, timers[i].label, t.ink, a);
  gfx::arc(64, 106, 45, 5, 0, float(left) / timers[i].total, PINK, a);
}

void playPage(uint8_t a, uint32_t now, const Theme &t) {
  char buf[40];
  text(FONT_BIG, 9, 25, "Play", t.ink, a);
  snprintf(buf, sizeof buf, "Level %d friend", level());
  text(FONT_READ, 9, 42, buf, t.accent, a);
  if (data.settings.lidMedal) medal(112, 40, data.settings.lidMedal, 1, a);
  int into = data.settings.points % POINTS_PER_LEVEL;
  for (int i = 0; i < 5; ++i) {  // five hearts, half a heart per point
    drawMask(ICON_HEART, 9 + i * 14, 48, WHITE, A(150, a));
    float part = clamp01((into - i * 2) / 2.f);
    setClip(0, 0, int(9 + i * 14 + 11 * part) + 0, H);
    if (part > 0) drawMask(ICON_HEART, 9 + i * 14, 48, PINK, a);
    setClip();
  }
  for (int i = 0; i < 4; ++i) {
    float p = fmodf(now / 3200.f + i * .27f, 1.f);
    food(i, (i % 2 ? 108 : 14) + 6 * sinf(p * 6 + i), 62 + p * 92, .85f, p * 6, A(uint8_t(255 * clamp01(fminf(p, 1 - p) * 8)), a));
  }
}

void morePage(uint8_t a, uint32_t now, const Theme &t) {
  text(FONT_BIG, 9, 25, "More", t.ink, a);
  text(FONT_READ, 9, 43, "Scan, ask, sound", t.ink, a);
  text(FONT_READ, 9, 58, "and your phone", t.ink, a);
  const Mask *icons[] = {&ICON_CAMERA, &ICON_CHAT, &ICON_SPEAKER, &ICON_PHONE};
  for (int i = 0; i < 4; ++i) {
    float ang = now / 2600.f + i * 1.5708f, x = 102 + 13 * cosf(ang), y = 112 + 25 * sinf(ang);
    fillCircle(x, y, 11, i % 2 ? PINK : WHITE, a);
    drawMask(*icons[i], int(x) - 7, int(y) - 7, i % 2 ? WHITE : COBALT, a);
  }
}

uint16_t pageBg(int p) { return p == HOME && isNight() ? NAVY : THEMES[p].bg; }

void drawPages(uint32_t now, uint8_t a) {
  float pos = pagePos.value(now);
  int first = int(floorf(pos));
  for (int k = first; k <= first + 1; ++k) {
    float off = (k - pos) * W;
    if (fabsf(off) >= W) continue;
    int p = ((k % PAGE_COUNT) + PAGE_COUNT) % PAGE_COUNT;
    setOrigin(0, 0);
    fillRect(int(roundf(off)), 0, W, H, pageBg(p), a);
    setOrigin(int(roundf(off * 1.25f)), 0);  // words run a little ahead of the background
    static void (*const DRAW[PAGE_COUNT])(uint8_t, uint32_t, const Theme &) = {homePage, cookPage, kitchenPage, shopPage, timersPage, playPage, morePage};
    DRAW[p](a, now, THEMES[p]);
  }
  setOrigin(0, 0);
  if (!(page == HOME && resting)) pageDots(page == HOME && isNight() ? WHITE : theme().ink, a);
}

// ---------------- lists ----------------
struct Row {
  char title[84] = "", sub[56] = "", badge[16] = "";
  const Mask *icon = nullptr;
  int food = -1;
  int8_t tick = -1;      // checkbox: -1 none, 0 empty, 1 ticked
  bool urgent = false, strong = false;
  float bar = -1;
};

int rowCount() {
  switch (view) {
    case View::Today: return 1 + data.plannedCount;
    case View::Ideas: return data.suggestionCount;
    case View::Kitchen: return data.kitchenCount;
    case View::Food: return 2;
    case View::Shop: return data.shopCount + 1;
    case View::Pick: return data.search == Job::Done ? data.pickCount : 0;
    case View::Timers: return timerCount() + 1;
    case View::TimerMenu: return 3;
    case View::PlayMenu: return 4;
    case View::Dress: return remi::OUTFITS;
    case View::More: return 7;
    case View::Scan: return 4;
    case View::Questions: return QUESTION_COUNT;
    default: return 0;
  }
}

void fillRow(int i, Row &r, uint32_t now) {
  switch (view) {
    case View::Today:
      if (!i) {
        if (data.kcal < 0) snprintf(r.title, sizeof r.title, "No numbers yet");
        else snprintf(r.title, sizeof r.title, "%d kcal", data.kcal);
        if (data.proteinTarget > 0) snprintf(r.sub, sizeof r.sub, "Protein %d of %d g", data.protein, data.proteinTarget);
        else if (data.kcal >= 0) snprintf(r.sub, sizeof r.sub, "Protein %d g", data.protein);
        if (data.kcalTarget > 0) { snprintf(r.badge, sizeof r.badge, "of %d", data.kcalTarget); r.bar = float(data.kcal) / data.kcalTarget; }
        break;
      }
      snprintf(r.title, sizeof r.title, "%s", data.planned[i - 1].name);
      snprintf(r.sub, sizeof r.sub, "%s \x7f press to cook", MEAL_NAMES[data.planned[i - 1].mealType < 5 ? data.planned[i - 1].mealType : 4]);
      break;
    case View::Ideas: {
      const Suggestion &s = data.suggestions[i];
      snprintf(r.title, sizeof r.title, "%s", s.name);
      if (s.have >= s.need) snprintf(r.sub, sizeof r.sub, "%d min \x7f you have it all", s.minutes);
      else snprintf(r.sub, sizeof r.sub, "%d min \x7f missing %d", s.minutes, s.need - s.have);
      break;
    }
    case View::Kitchen: {
      const KitchenItem &k = data.kitchen[i];
      snprintf(r.title, sizeof r.title, "%s", k.name);
      snprintf(r.sub, sizeof r.sub, "%s %s", k.amount, unitShort(k.unit));
      expiryLabel(r.badge, sizeof r.badge, k.daysLeft);
      r.urgent = k.daysLeft <= 2;
      break;
    }
    case View::Food:
      snprintf(r.title, sizeof r.title, i ? "Threw it out" : "Used it up");
      snprintf(r.sub, sizeof r.sub, i ? "No hard feelings" : "Yum! Off the shelf");
      r.icon = i ? &ICON_TRASH : &ICON_TICK;
      break;
    case View::Shop: {
      if (i == data.shopCount) {
        int n = checkedCount();
        if (n) snprintf(r.title, sizeof r.title, "Put away %d", n);
        else snprintf(r.title, sizeof r.title, "Tick what you bought");
        snprintf(r.sub, sizeof r.sub, n ? "Into the kitchen" : "Then I'll put it away");
        r.strong = n > 0;
        break;
      }
      const ShopItem &s = data.shop[i];
      snprintf(r.title, sizeof r.title, "%s", s.name);
      snprintf(r.sub, sizeof r.sub, "%s %s", s.amount, unitShort(s.unit));
      r.tick = s.checked;
      break;
    }
    case View::Pick: snprintf(r.title, sizeof r.title, "%s", data.picks[i].name); snprintf(r.sub, sizeof r.sub, "Press to add it"); break;
    case View::Timers: {
      int k = timerAt(i);
      if (k < 0) { snprintf(r.title, sizeof r.title, "New timer"); snprintf(r.sub, sizeof r.sub, "Up to four at once"); r.icon = &ICON_PLUS; break; }
      snprintf(r.title, sizeof r.title, "%s", timers[k].label);
      snprintf(r.sub, sizeof r.sub, timers[k].paused ? "Paused" : "Running");
      clock(r.badge, sizeof r.badge, timerLeft(timers[k], now));
      r.bar = float(timerLeft(timers[k], now)) / timers[k].total;
      break;
    }
    case View::TimerMenu: {
      bool p = timers[timerSel].paused;
      const char *n[] = {p ? "Carry on" : "Pause", "One more minute", "Cancel timer"};
      snprintf(r.title, sizeof r.title, "%s", n[i]);
      if (timers[timerSel].on) { clock(r.sub, sizeof r.sub, timerLeft(timers[timerSel], now)); strncat(r.sub, " left", sizeof r.sub - strlen(r.sub) - 1); }
      r.icon = i == 0 ? &ICON_TIMER : i == 1 ? &ICON_PLUS : &ICON_TRASH;
      break;
    }
    case View::PlayMenu: {
      const char *n[] = {"Feed Remi", "Pot Lid", "Dress up", "Cuddle"};
      static const char *const WON[] = {"Guard Remi", "Bronze \x7f best %d", "Silver \x7f best %d", "Gold! \x7f best %d"};
      snprintf(r.title, sizeof r.title, "%s", n[i]);
      if (i == 0) snprintf(r.sub, sizeof r.sub, data.settings.best ? "Your best: %d" : "Catch the food", data.settings.best);
      else if (i == 1) snprintf(r.sub, sizeof r.sub, WON[data.settings.lidMedal], data.settings.lidBest);
      else if (i == 2) snprintf(r.sub, sizeof r.sub, "%d of %d unlocked", unlockedCount(), remi::OUTFITS);
      else snprintf(r.sub, sizeof r.sub, "He likes that");
      r.icon = i < 2 ? &ICON_PLAY : i == 2 ? &ICON_HANGER : &ICON_HEART;
      break;
    }
    case View::Dress:
      snprintf(r.title, sizeof r.title, "%s", unlocked(i) ? remi::OUTFIT_NAMES[i] : "???");
      if (unlocked(i)) snprintf(r.sub, sizeof r.sub, data.settings.outfit == i ? "Wearing it" : "Press to wear");
      else if (i == CROWN) snprintf(r.sub, sizeof r.sub, "Gold in Pot Lid");
      else snprintf(r.sub, sizeof r.sub, "Reach level %d", i + 1);
      r.tick = data.settings.outfit == i;
      break;
    case View::More: {
      const char *n[] = {"Scan", "Ask Remi", "Phone setup", "Volume", "Hey Remi", "Update", "About"};
      const Mask *ic[] = {&ICON_CAMERA, &ICON_CHAT, &ICON_PHONE, &ICON_SPEAKER, &ICON_EAR, &ICON_UPDATE, &ICON_INFO};
      const char *s[] = {"Codes, receipts", "Five quick questions", "Remote and Wi-Fi", "Or press and turn", "Wake by voice", "New software by Wi-Fi", "Version and Wi-Fi"};
      snprintf(r.title, sizeof r.title, "%s", n[i]);
      snprintf(r.sub, sizeof r.sub, "%s", s[i]);
      r.icon = ic[i];
      if (i == 3) snprintf(r.badge, sizeof r.badge, "%d", data.settings.volume);
      if (i == 4) snprintf(r.badge, sizeof r.badge, !data.settings.wake ? "Off" : data.wakeResting ? "Resting" : "On");
      break;
    }
    case View::Scan: snprintf(r.title, sizeof r.title, "%s", SCAN_MODES[i]); snprintf(r.sub, sizeof r.sub, "%s", SCAN_HINTS[i]); r.icon = SCAN_ICONS[i]; break;
    case View::Questions: snprintf(r.title, sizeof r.title, "%s", QUESTIONS[i]); snprintf(r.sub, sizeof r.sub, "Press to ask"); break;
    default: break;
  }
}

// The row in focus grows and shows its full name and details; the others stay quiet. Everything glides between the two.
void drawList(uint32_t now, uint8_t a, int dx) {
  int n = rowCount();
  constexpr float SMALL = 22, GROW = 18, TOP = 32, ROOM = 126;
  float dt = fminf(.1f, (now - lastFrameMs) / 1000.f), k = 1 - expf(-dt / .045f);
  int s = sel < 0 ? 0 : sel >= n ? n - 1 : sel;
  selY += (s - selY) * k;
  float total = n * SMALL + GROW, want = s * SMALL + (SMALL + GROW) / 2 - ROOM / 2;
  want = fmaxf(0, fminf(want, total - ROOM));
  scrollY = scrollY < 0 ? want : scrollY + (want - scrollY) * k;
  setClip(0, 27, W, H);
  float y = TOP - scrollY, dim = sel < 0 ? 0 : 1;
  for (int i = 0; i < n; ++i) {
    float f = fmaxf(0, 1 - fabsf(i - selY)), h = SMALL + GROW * f;
    float slot = y;
    y += h;
    if (slot > H || slot + h < 27) continue;
    Row r;
    fillRow(i, r, now);
    int top = int(roundf(slot)), x = dx + 12, right = dx + 118;
    bool on = f > .5f && dim > 0;
    uint16_t ink = on ? WHITE : INK;
    if (f > .02f) fillRoundRect(dx + 5, top + 1, 118, int(h) - 2, 11, COBALT, A(uint8_t(255 * f * (sel < 0 ? .25f : 1)), a));
    else if (r.strong) fillRoundRect(dx + 5, top + 1, 118, int(h) - 2, 11, PALE_PINK, a);
    int mid = top + int(11 + 3 * f);
    if (r.icon) {
      drawMask(*r.icon, x + (14 - r.icon->w) / 2, top + int(h / 2) - r.icon->h / 2, on ? LEMON : COBALT, a);
      x += 20;
    }
    if (r.tick >= 0) {
      float cy = top + h / 2;
      if (r.tick) { fillCircle(x + 6, cy, 6.5f, on ? LEMON : COBALT, a); drawMask(ICON_CHECK, x + 2, int(cy) - 4, on ? COBALT : WHITE, a); }
      else gfx::ring(x + 6, cy, 6.5f, 1.5f, on ? WHITE : GREY, a);
      x += 19;
    }
    int badge = r.badge[0] ? textWidth(FONT_SMALL, r.badge) + 10 : 0;
    if (badge) {
      int by = f > .5f ? top + 21 : top + 5;
      fillRoundRect(right - badge, by, badge, 13, 6, r.urgent ? PINK : on ? LEMON : PALE_LEMON, a);
      textCentered(FONT_SMALL, right - badge / 2, by + 10, r.badge, r.urgent ? WHITE : COBALT, a);
    }
    int titleW = right - x - (f > .5f ? 0 : badge ? badge + 4 : 0);
    label(f > .5f ? FONT_READ : FONT_LABEL, x, mid + 4, titleW, r.title, ink, a, f > .9f && sel >= 0 ? focusAt : 0);
    if (f > .3f && r.sub[0]) label(FONT_SMALL, x, top + 31, right - x - (badge ? badge + 4 : 0), r.sub, on ? PALE_LEMON : GREY, A(uint8_t(255 * clamp01((f - .3f) / .7f)), a));
    if (r.bar >= 0 && f > .6f) {
      fillRoundRect(x, top + 35, right - x, 3, 1, WHITE, A(70, a));
      fillRoundRect(x, top + 35, int((right - x) * clamp01(r.bar)), 3, 1, r.bar > 1 ? PINK : LEMON, a);
    }
  }
  if (total > ROOM && n) {  // a hair of a scrollbar
    float len = ROOM * ROOM / total;
    fillRoundRect(125, int(TOP + (ROOM - len) * scrollY / (total - ROOM)), 2, int(len), 1, INK, A(60, a));
  }
  setClip();
}

void emptyList(uint32_t now, uint8_t a) {
  const char *big = "Nothing here yet", *small = "";
  if (view == View::Pick) {
    if (data.search == Job::Working) { dots(96, now, COBALT, a); big = data.pickQuery; small = "Looking for it"; }
    else if (data.search == Job::Failed) { big = "I couldn't look it up"; small = "Is the Wi-Fi on?"; }
    else { big = "I don't know that one"; small = "Try another word"; }
  }
  if (view == View::Kitchen) small = "Put away some shopping";
  if (view == View::Ideas) small = "Add food first";
  heading(FONT_READ, 8, 64, 112, 16, 2, big, INK, a, true);
  textCentered(FONT_SMALL, 64, 118, small, GREY, a);
}

// ---------------- other views ----------------
const char *title() {
  switch (view) {
    case View::Today: return "Today";
    case View::Ideas: return "Ideas";
    case View::Kitchen: return "Kitchen";
    case View::Food: return data.kitchenCount > foodSel ? data.kitchen[foodSel].name : "Food";
    case View::Shop: return "To buy";
    case View::Pick: return "Add which?";
    case View::Timers: return "Timers";
    case View::TimerMenu: return timers[timerSel].label;
    case View::PlayMenu: return "Play";
    case View::Dress: return "Dress up";
    case View::More: return "More";
    case View::Scan: return "Scan";
    case View::Questions: return "Ask Remi";
    case View::Steps: { static char b[20]; snprintf(b, sizeof b, "Step %d of %d", step + 1, data.stepCount); return b; }
    case View::Recipe: return data.recipeName[0] && data.recipe != Job::Working ? data.recipeName : "Recipe";
    case View::Finder: case View::Result: return SCAN_MODES[data.scanMode & 3];
    case View::Connect: return data.pairCode[0] ? "Pair" : data.setupSsid[0] ? "Set up" : "Phone";
    case View::Volume: return "Volume";
    case View::Feed: return "Feed Remi";
    case View::Lid: return "Pot Lid";
    case View::Dial: return "New timer";
    case View::Update: return "Update";
    case View::About: return "About";
    default: return "";
  }
}

int stepParts() { int n = layout(data.steps[step].text, 112); return n < 1 ? 1 : (n + 4) / 5; }

void recipeView(uint8_t a, uint32_t now, int dx) {
  if (data.recipe == Job::Working) { textCentered(FONT_READ, 64 + dx, 84, "Finding the recipe", INK, a); dots(106, now, COBALT, a); return; }
  int n = heading(FONT_TITLE, 10 + dx, 52, 108, 17, 3, data.recipeName, INK, a);
  char buf[48];
  snprintf(buf, sizeof buf, "%d min \x7f %d steps", data.recipeMinutes, data.stepCount);
  text(FONT_LABEL, 10 + dx, 54 + n * 17, buf, COBALT, a);
  if (n < 3) for (int i = 0; i < 4; ++i) food(i, 22 + dx + i * 28, 116 - 4 * fabsf(sinf(now / 330.f + i * .8f)), 1, sinf(now / 330.f + i) * .15f, a);
  pill(64 + dx, 134, "Start cooking", sel < 0 ? GREY : PINK, WHITE, a);
}

int stepTimer() {
  char name[28];
  snprintf(name, sizeof name, "Step %d", step + 1);
  for (int i = 0; i < MAX_TIMERS; ++i) if (timers[i].on && !strcmp(timers[i].label, name)) return i;
  return -1;
}

void stepsView(uint8_t a, uint32_t now, int dx) {
  int seg = data.stepCount > 0 ? data.stepCount : 1, x = 8;
  for (int i = 0; i < seg; ++i) {
    int w = (112 - (seg - 1) * 2) * (i + 1) / seg - (112 - (seg - 1) * 2) * i / seg;
    fillRoundRect(x, 33, w, 4, 2, i <= step ? PINK : INK, A(i <= step ? 255 : 40, a));
    x += w + 2;
  }
  int parts = stepParts();
  if (stepPart >= parts) stepPart = parts - 1;
  for (int i = 0; i < 5; ++i) drawLine(stepPart * 5 + i, 8 + dx, 112, 54 + i * 16, INK, a);
  char buf[40];
  int k = stepTimer(), mins = data.steps[step].minutes;
  if (k >= 0) {
    clock(buf, sizeof buf, timerLeft(timers[k], now));
    fillRoundRect(8, 134, 112, 20, 10, PALE_PINK, a);
    fillRoundRect(8, 134, 20 + int(92.f * timerLeft(timers[k], now) / timers[k].total), 20, 10, PINK, a);
    textCentered(FONT_LABEL, 64, 148, buf, INK, a);
  } else if (mins > 0) {
    snprintf(buf, sizeof buf, "Start %d min", mins);
    pill(64, 134, buf, COBALT, WHITE, a);
  } else textCentered(FONT_SMALL, 64, 148, step + 1 < data.stepCount ? "Turn for the next step" : "Turn when it's done", GREY, a);
  if (parts > 1)
    for (int i = 0; i < parts; ++i) fillCircle(124, 80 + i * 7 - parts * 3, 1.6f, i == stepPart ? PINK : GREY, a);
}

void confetti(uint32_t now, uint32_t since, uint8_t a) {
  static const uint16_t C[] = {PINK, COBALT, WHITE, LEMON};
  float t = (now - since) / 1000.f;
  for (int i = 0; i < 26; ++i) {
    float x = fmodf(i * 37.7f, 128), delay = fmodf(i * .137f, .9f), fall = fmodf(fmaxf(0, t - delay) * (.42f + fmodf(i * .071f, .3f)), 1.3f);
    if (t < delay) continue;
    float w = 4 * fabsf(cosf(t * 5 + i)) + 1;
    fillRoundRect(int(x + 7 * sinf(t * 2 + i)), int(fall * 150) - 12, int(w), 5, 1, C[i % 4], a);
  }
}

// ---- Feed Remi: turn to run, catch the food, dodge the rotten stuff ----
struct Drop { float x, y, v, spin; int kind; bool on; } drops[7];
struct Game { float target = 64; int score = 0, lives = 3, combo = 0; bool over = false, record = false; uint32_t startAt = 0, nextAt = 0, overAt = 0; } game;
uint32_t gameSeed = 99;
float grnd() { gameSeed = gameSeed * 1664525u + 1013904223u; return (gameSeed >> 8) / 16777216.f; }

void startGame() {
  game = Game();
  game.startAt = nowMs();
  game.nextAt = game.startAt + 1300;
  gameSeed ^= game.startAt;
  for (auto &d : drops) d.on = false;
}

void endGame(uint32_t now) {
  game.over = true;
  game.overAt = now;
  game.record = game.score > data.settings.best;
  if (game.record) data.settings.best = uint16_t(game.score);
  saveSettings();
  playSfx(Sfx::GameOver);
  if (game.score >= 5) award(1);
}

void tickGame(uint32_t now) {
  if (game.over) return;
  float dt = fminf(.05f, (now - lastFrameMs) / 1000.f);
  if (now >= game.nextAt) {
    for (auto &d : drops) {
      if (d.on) continue;
      d = {14 + grnd() * 100, -12, 42 + fminf(80, game.score * 1.9f) + grnd() * 14, grnd() * 6, int(grnd() * 4), true};
      if (game.score > 5 && grnd() < .24f) d.kind = 4;
      break;
    }
    game.nextAt = now + uint32_t(fmaxf(430, 1250 - game.score * 24.f));
  }
  bool near = false;
  for (auto &d : drops) {
    if (!d.on) continue;
    d.y += d.v * dt; d.spin += dt * 2.4f;
    float gap = fabsf(d.x - remi::x());
    if (d.y > 78 && d.y < 124 && gap < 22 && d.kind < 4) near = true;
    if (d.y > 104 && d.y < 126 && gap < 17) {
      d.on = false;
      if (d.kind == 4) { --game.lives; game.combo = 0; playSfx(Sfx::Ouch); remi::feel(Mood::Dizzy, 700); }
      else { ++game.score; playSfx(Sfx::Chomp, game.combo < 14 ? game.combo : 14); ++game.combo; remi::feel(game.combo % 8 ? Mood::Happy : Mood::Love, 260); }
    } else if (d.y > H + 10) {
      d.on = false;
      if (d.kind < 4) { --game.lives; game.combo = 0; playSfx(Sfx::Edge); remi::feel(Mood::Worried, 500); }
    }
    if (game.lives <= 0) { endGame(now); break; }
  }
  remi::base(near ? Mood::Excited : Mood::Calm);
}

void gameView(uint32_t now) {
  char buf[40];
  fill(BG);
  if (game.over) {
    if (game.record) confetti(now, game.overAt, 255);
    snprintf(buf, sizeof buf, "%d", game.score);
    textCentered(FONT_TIME, 64, 40, buf, COBALT);
    snprintf(buf, sizeof buf, "Best: %d", data.settings.best);
    textCentered(FONT_READ, 64, 56, game.record ? "New record!" : buf, game.record ? PINK_TEXT : INK);
    pill(64, 139, sel < 0 ? "Press to leave" : "Play again", COBALT, WHITE, 255);
    return;
  }
  for (int i = 0; i < 5; ++i) fillCircle(12 + i * 26, 160, 17, blend(BG, WHITE, 70));
  uint32_t t = now - game.startAt;
  if (t < 1500) {
    uint8_t a = uint8_t(255 * clamp01((1500 - t) / 300.f));
    textCentered(FONT_BIG, 64, 50, "Feed me!", COBALT, a);
    textCentered(FONT_LABEL, 64, 66, "Turn to run", INK, a);
  }
  for (auto &d : drops) {
    if (!d.on) continue;
    if (d.kind < 4) { food(d.kind, d.x, d.y, 1, sinf(d.spin) * .5f, 255); continue; }
    fillCircle(d.x, d.y, 9, INK);  // rotten: don't eat
    drawMask(ICON_TRASH, int(d.x) - 7, int(d.y) - 7, WHITE);
  }
  snprintf(buf, sizeof buf, "%d", game.score);
  text(FONT_FIGURE, 7, 25, buf, COBALT);
  for (int i = 0; i < 3; ++i) drawMask(ICON_HEART, 85 + i * 13, 8, i < game.lives ? PINK : WHITE, i < game.lives ? 255 : 120);
}

// ---- Pot Lid: turn the lid round Remi, let the good food in, bounce the rotten stuff back (rules in potlid.h) ----
constexpr float LX = 64, LY = 92;
constexpr uint32_t LID_AGAIN_MS = 900;  // the presses of a lost fight don't start the next one
potlid::World lid;
struct { uint32_t at = 0, sparkAt = 0, endAt = 0, saidAt = 0, pausedAt = 0; float shown = 0, sx = 0, sy = 0, dt = 0; int won = 0; bool paused = false, record = false; const char *spark = "", *said = ""; uint16_t c = WHITE; } lids;
bool lidOn() { return view == View::Lid && !lid.over && !lids.paused; }
float lidX(float a, float r) { return LX + r * sinf(a * 6.2831853f); }
float lidY(float a, float r) { return LY - r * cosf(a * 6.2831853f); }

void startLid() {
  uint32_t now = nowMs();
  lid.start(now ^ gameSeed);
  lids = {};
  lids.at = now;
}
void pauseLid() { if (lidOn()) { lids.paused = true; lids.pausedAt = nowMs(); sel = 0; } }

void endLid(uint32_t now) {
  Settings &s = data.settings;
  int m = lid.won ? 3 : lid.score >= potlid::SILVER ? 2 : lid.score >= potlid::BRONZE ? 1 : 0;
  lids.endAt = now;
  lids.won = m;
  lids.record = lid.score > s.lidBest;
  if (lids.record) s.lidBest = uint16_t(lid.score);
  int gained = m > s.lidMedal ? m - s.lidMedal : 0;
  if (gained) s.lidMedal = uint8_t(m);
  saveSettings();
  playSfx(m ? Sfx::Success : Sfx::GameOver);
  award((m > 0) + gained * 2);
  if (gained && m == 3) { showToast("Crown unlocked!"); toastUntil += 2500; playSfx(Sfx::LevelUp); }
  sel = 0;
}

void lidEvents(uint16_t what, uint32_t now) {
  using namespace potlid;
  if (!what) return;
  auto spark = [&](const char *s, uint16_t c) { lids.sparkAt = now; lids.sx = lidX(lid.hitA, lid.hitR); lids.sy = lidY(lid.hitA, lid.hitR); lids.spark = s; lids.c = c; };
  if (what & BLOCKED) { spark("", LEMON); playSfx(Sfx::Tick, lid.streak % 12); }
  if (what & ATE) { spark("", WHITE); playSfx(Sfx::Chomp, lid.streak < 14 ? lid.streak : 14); remi::feel(Mood::Happy, 300); }
  if (what & BOUNCED) { spark("+3", LEMON); playSfx(Sfx::Boing); remi::feel(Mood::Excited, 350); }
  if (what & BOSS_HIT) { spark("+5", PINK); playSfx(Sfx::Chomp, lid.bossHits * 2); remi::feel(Mood::Excited, 600); }
  if (what & HURT) { spark("", PINK); playSfx(Sfx::Ouch); remi::feel(Mood::Dizzy, 700); }
  if (what & WAVE) {
    lids.said = what & HEART ? "A heart back!" : lid.boss() ? "Bounce it back!" : lid.wave == 5 ? "Now they curve" : lid.wave == 2 ? "Press: bounce it" : "";
    playSfx(Sfx::Page, lid.wave); remi::feel(Mood::Love, 900);
  }
  if (what & (WON | LOST)) endLid(now);
}

void tickLid(uint32_t now) {
  if ((talking || ring >= 0) && lidOn()) pauseLid();
  if (!lidOn()) return;
  // Slow frames are played in small steps, so nothing jumps through the lid.
  float dt = fminf(.12f, (now - lastFrameMs) / 1000.f);
  uint16_t what = 0;
  for (; dt > 0 && !lid.over; dt -= .02f) what |= lid.step(fminf(dt, .02f));
  lidEvents(what, now);
  lids.shown += (lid.lidAt() - lids.shown) * .6f;
  bool near = false;
  for (auto &t : lid.things) near |= t.on && !t.back && t.kind != potlid::ROTTEN && t.r < 52;
  remi::base(near ? Mood::Excited : lid.hearts == 1 ? Mood::Worried : Mood::Focused);
}

void lidEnd(uint32_t now) {
  char buf[40];
  int score = lid.score, more = lid.wave == potlid::WAVES ? potlid::BOSS_HITS - lid.bossHits : 0;
  if (lids.won) confetti(now, lids.endAt, 255);
  snprintf(buf, sizeof buf, "%d", score);
  textCentered(FONT_TIME, lids.won ? 50 : 64, 40, buf, LEMON);
  if (lids.won) medal(64 + textWidth(FONT_TIME, buf) / 2 + 4, 25, lids.won, 1.3f, 255);
  if (lid.won) snprintf(buf, sizeof buf, "You beat it!");
  else if (more) snprintf(buf, sizeof buf, "%d more hit%s for gold", more, more == 1 ? "" : "s");  // so close
  else if (lids.won == 2) snprintf(buf, sizeof buf, "Gold: beat wave 10");
  else snprintf(buf, sizeof buf, "%d more for %s", (lids.won ? potlid::SILVER : potlid::BRONZE) - score, lids.won ? "silver" : "bronze");
  textCentered(FONT_LABEL, 64, 56, buf, WHITE);
  if (lids.record) textCentered(FONT_LABEL, 64, 70, "New record!", LEMON);
  if (now - lids.endAt > LID_AGAIN_MS) pill(64, 139, sel < 0 ? "Press to leave" : "Play again", LEMON, INK, 255);
}

void bossView(uint32_t now) {
  float x = lidX(lid.bossAt(), potlid::BOSS_R), y = lidY(lid.bossAt(), potlid::BOSS_R);
  bool hit = lids.c == PINK && lids.spark[0] && now - lids.sparkAt < 160;
  fillCircle(x, y, 17, WHITE);
  fillCircle(x, y, 15.5f, hit ? WHITE : GREY);
  for (int i = 0; i < 4; ++i) fillCircle(x - 9 + i * 6, y + (i % 2 ? 9 : -9 + i), 2.2f, INK, 90);  // mould
  for (int s = -1; s <= 1; s += 2) {
    fillCircle(x + s * 5.5f, y - 1, 3, WHITE); fillCircle(x + s * 5, y, 1.6f, INK);
    line(x + s * 2.5f, y - 4, x + s * 9, y - 7, 1, INK);
  }
  line(x - 5, y + 7, x, y + 5, 1, INK); line(x, y + 5, x + 5, y + 7, 1, INK);
  if (lid.resting()) return;
  for (int i = 0; i < potlid::BOSS_HITS; ++i) fillCircle(44 + i * 10, 152, 3, i < potlid::BOSS_HITS - lid.bossHits ? PINK : WHITE, i < potlid::BOSS_HITS - lid.bossHits ? 255 : 60);
}

void lidView(uint32_t now) {
  char buf[40];
  fill(COBALT);
  if (lid.over) { lidEnd(now); return; }
  gfx::ring(LX, LY, 31, 1, WHITE, 45);
  if (lids.paused) {
    textCentered(FONT_BIG, 64, 32, "Paused", WHITE);
    textCentered(FONT_LABEL, 64, 48, "Turn left to leave", WHITE);
    pill(64, 139, sel < 0 ? "Press to leave" : "Keep playing", LEMON, INK, 255);
    return;
  }
  if (lid.boss()) bossView(now);
  for (auto &t : lid.things) {
    if (!t.on) continue;
    float x = lidX(t.a, t.r), y = lidY(t.a, t.r);
    if (t.kind != potlid::ROTTEN) { food(t.kind, x, y, .95f, sinf(t.r * .12f) * .4f, 255); continue; }
    fillCircle(x, y, 8.5f, t.back ? LEMON : WHITE);
    fillCircle(x, y, 7, INK);
    drawMask(ICON_TRASH, int(x) - 7, int(y) - 7, WHITE);
  }
  float half = lid.half(), p = (now - lids.sparkAt) / 380.f;
  bool flash = lids.sparkAt && p < .35f && lids.spark[0];
  arc(LX, LY, 34, 6, lids.shown - half, half * 2, flash ? WHITE : LEMON);
  fillCircle(lidX(lids.shown, 36), lidY(lids.shown, 36), 3.6f, PINK);  // the lid's handle
  if (lids.sparkAt && p < 1) {
    uint8_t a = uint8_t(255 * (1 - p));
    gfx::ring(lids.sx, lids.sy, 5 + 13 * p, 2, lids.c, a);
    if (lids.spark[0]) textCentered(FONT_LABEL, int(fmaxf(12, fminf(116, lids.sx))), int(lids.sy - 8 - 10 * p), lids.spark, WHITE, a);
  }
  snprintf(buf, sizeof buf, "%d", lid.score);
  if (lid.boss() && !lid.resting()) text(FONT_LABEL, 6, 156, buf, LEMON); else if (!lid.boss()) text(FONT_FIGURE, 7, 25, buf, LEMON);  // out of the boss's way
  for (int i = 0; i < potlid::HEARTS; ++i) drawMask(ICON_HEART, 85 + i * 13, 8, i < lid.hearts ? PINK : WHITE, i < lid.hearts ? 255 : 90);
  if (lid.resting()) {
    if (lid.boss()) snprintf(buf, sizeof buf, "The mouldy one!"); else snprintf(buf, sizeof buf, "Wave %d", lid.wave);
    pill(64, 124, buf, WHITE, COBALT, 255);
    textCentered(FONT_LABEL, 64, 155, lid.wave == 1 ? "Block rotten food" : lids.said, WHITE);
    if (lid.wave == 1) textCentered(FONT_LABEL, 64, 46, "Let good food in", WHITE);
  }
}

// ---- QR, camera ----
uint8_t qrBuf[160];
QRCode qr;
char qrText[96] = "";
bool qrOk = false;

void connectView(uint8_t a, uint32_t now) {
  if (data.pairCode[0]) {  // first run: pair from the Remi app, like signing in a TV
    textCentered(FONT_LABEL, 64, 50, "Your code", GREY, a);
    textCentered(FONT_FIGURE, 64, 82, data.pairCode, COBALT, a);
    textCentered(FONT_READ, 64, 110, "In the Remi app:", INK, a);
    textCentered(FONT_LABEL, 64, 128, "More > Pair a Remi", INK, a);
    return;
  }
  char want[96];
  bool setup = data.setupSsid[0];
  if (setup) snprintf(want, sizeof want, "WIFI:T:WPA;S:%s;P:%s;;", data.setupSsid, data.setupPass);
  else snprintf(want, sizeof want, "%s", data.remoteUrl);
  if (strcmp(want, qrText)) {
    snprintf(qrText, sizeof qrText, "%s", want);
    qrOk = want[0] && qrcode_initText(&qr, qrBuf, 3, ECC_LOW, want) == 0;
  }
  if (!qrOk) { textCentered(FONT_READ, 64, 80, "Starting Wi-Fi", INK, a); dots(100, now, COBALT, a); return; }
  int x0 = 64 - qr.size * 3 / 2, y0 = 33;  // version 3: 29 modules, 87 px
  for (int y = 0; y < qr.size; ++y)
    for (int x = 0; x < qr.size; ++x)
      if (qrcode_getModule(&qr, x, y)) fillRect(x0 + x * 3, y0 + y * 3, 3, 3, INK, a);
  textCentered(FONT_LABEL, 64, 137, setup ? "Scan to join Remi" : "Scan for the remote", INK, a);
  textCentered(FONT_SMALL, 64, 150, setup ? "then open 192.168.4.1" : data.remoteUrl, COBALT, a);
}

void finderView(uint32_t now, uint8_t a) {
  const int x = 8, y = 33, w = 112, h = 92;
  static const uint8_t BOX[][2] = {{76, 40}, {64, 68}, {60, 68}, {48, 68}};  // target size: barcode, label, list, receipt
  const int bw = BOX[data.scanMode & 3][0], bh = BOX[data.scanMode & 3][1], bx = 64 - bw / 2, by = y + 38 - bh / 2;
  bool live = cameraPreview(fb, x, y, w, h);
  if (live) {
    for (int right = 0; right < 2; ++right)
      for (int low = 0; low < 2; ++low) {  // a corner mark at each end of the box
        fillRect(right ? bx + bw - 12 : bx, low ? by + bh - 2 : by, 12, 2, LEMON, a);
        fillRect(right ? bx + bw - 2 : bx, low ? by + bh - 12 : by, 2, 12, LEMON, a);
      }
    fillRect(x, y + h - 15, w, 15, NAVY, a);
    textCentered(FONT_SMALL, 64, y + h - 4, "Hold it 15 cm away", WHITE, a);
  } else {
    fillRoundRect(x, y, w, h, 10, NAVY, a);
    drawMask(*SCAN_ICONS[data.scanMode & 3], 56, 58, LEMON, a);
    textCentered(FONT_SMALL, 64, 94, data.hasCamera ? "Camera is waking up" : "No camera yet", WHITE, a);
    textCentered(FONT_SMALL, 64, 108, data.hasCamera ? "Press to snap" : "Send a photo by phone", PALE_LEMON, a);
  }
  float sweep = 0.5f + 0.5f * sinf(now / 450.f);
  if (live) fillRoundRect(bx + 4, by + 4 + int((bh - 10) * sweep), bw - 8, 2, 1, PINK, A(220, a));
  else fillRoundRect(x + 8, y + 8 + int((h - 16) * sweep), w - 16, 2, 1, PINK, A(220, a));
  if (snapAt || data.scan == Job::Working) textCentered(FONT_LABEL, 64, 146, snapAt || !data.scanShot ? "Hold still..." : "Reading it...", INK, a);
  else pill(64, 133, data.hasCamera ? "Snap" : "Waiting for a photo", data.hasCamera ? PINK : GREY, WHITE, a);
}

void resultView(uint8_t a) {
  label(FONT_READ, 10, 50, 108, data.scanTitle, INK, a);
  for (int i = 0; i < data.scanLineCount && i < 5; ++i) label(FONT_LABEL, 10, 68 + i * 14, 108, data.scanLines[i], i ? GREY : COBALT, a);
  pill(64, 136, data.scanAction == 1 ? "Add to kitchen" : data.scanAction == 2 ? "Add to my list" : "Scan another", PINK, WHITE, a);
}

void dialView(uint32_t now, uint8_t a) {
  char buf[16];
  int m = int(dial);
  gfx::arc(64, 90, 50, 9, 0, 1, WHITE, A(36, a));
  for (int i = 0; i < 12; ++i) fillCircle(64 + 37 * sinf(i * .5236f), 90 - 37 * cosf(i * .5236f), i % 3 ? 1.2f : 2, WHITE, A(130, a));
  float turns = m <= 60 ? m / 60.f : fmodf(m, 60) / 60.f;
  if (m >= 60) gfx::arc(64, 90, 50, 9, 0, 1, PINK, A(110, a));
  gfx::arc(64, 90, 50, 9, 0, turns, PINK, a);
  float ang = turns * 6.2831853f, pop = 1 + .35f * clamp01(1 - (now - dialAt) / 160.f);
  if (m) fillCircle(64 + 45.5f * sinf(ang), 90 - 45.5f * cosf(ang), 7 * pop, WHITE, a);
  if (!m) { textCentered(FONT_BIG, 64, 97, "Back", WHITE, a); return; }
  if (m >= 60) snprintf(buf, sizeof buf, "%d:%02d", m / 60, m % 60); else snprintf(buf, sizeof buf, "%d", m);
  textCentered(m >= 60 ? FONT_BIG : FONT_TIME, 64, m >= 60 ? 97 : 101, buf, WHITE, a);
  textCentered(FONT_LABEL, 64, 115, m >= 60 ? "hours" : "min", LEMON, a);
  textCentered(FONT_LABEL, 64, 155, "Press to start", WHITE, A(220, a));
}

void volumeView(uint32_t now, uint8_t a) {
  char buf[8];
  gfx::arc(64, 90, 48, 9, .625f, .75f, INK, A(30, a));
  gfx::arc(64, 90, 48, 9, .625f, .75f * data.settings.volume / 10, COBALT, a);
  snprintf(buf, sizeof buf, "%d", data.settings.volume);
  textCentered(FONT_TIME, 64, 104, buf, COBALT, a);
  textCentered(FONT_LABEL, 64, 142, data.settings.volume ? "Press when it's right" : "Shhh. Timers too!", INK, a);
}

void updateView(uint8_t a, uint32_t now) {
  if (data.updatePercent >= 0) {
    char b[24];
    snprintf(b, sizeof b, "%d%%", data.updatePercent);
    textCentered(FONT_READ, 64, 66, "Learning new tricks", INK, a);
    textCentered(FONT_FIGURE, 64, 100, b, COBALT, a);
    fillRoundRect(14, 112, 100, 8, 4, INK, A(30, a));
    fillRoundRect(14, 112, 8 + data.updatePercent * 92 / 100, 8, 4, PINK, a);
    textCentered(FONT_LABEL, 64, 142, "Don't unplug me", PINK_TEXT, a);
    return;
  }
  if (!data.updateCode[0]) { textCentered(FONT_READ, 64, 84, "I need Wi-Fi first", INK, a); return; }
  textCentered(FONT_LABEL, 64, 48, "On your computer, open", INK, a);
  textCentered(FONT_READ, 64, 66, "remi.local/update", COBALT, a);
  textCentered(FONT_LABEL, 64, 90, "and type", INK, a);
  textCentered(FONT_FIGURE, 64, 118, data.updateCode, PINK_TEXT, a);
  textCentered(FONT_SMALL, 64, 146, "Works while this is open", GREY, a);
}

void aboutView(uint8_t a) {
  char b[64];
  text(FONT_TITLE, 10, 50, "Remi 2.1", COBALT, a);
  text(FONT_LABEL, 10, 68, "Wi-Fi", GREY, a);
  label(FONT_LABEL, 10, 82, 108, data.wifiName[0] ? data.wifiName : "Not connected", INK, a);
  text(FONT_LABEL, 10, 100, "My kitchen", GREY, a);
  text(FONT_LABEL, 10, 114, data.link == Link::Online ? "Up to date" : data.fromCache ? "From my memory" : "Not connected", INK, a);
  snprintf(b, sizeof b, "Friends since level 1, now %d", level());
  textFit(FONT_SMALL, 10, 138, 110, b, PINK_TEXT, a);
}

// Local answers from what Remi already knows about your kitchen: shown at once, and kept when the AI reply fails.
void answerQuestion(int q) {
  char *o = answer;
  size_t n = sizeof answer;
  if (q == 0) {
    if (!data.suggestionCount) { snprintf(o, n, "Add some food to your kitchen and I'll find recipes you can make."); return; }
    const Suggestion &s = data.suggestions[0];
    int w = snprintf(o, n, "You could make %s in about %d minutes. You have %d of the %d ingredients.", s.name, s.minutes, s.have, s.need);
    if (data.suggestionCount > 1 && w < int(n)) snprintf(o + w, n - w, " Or try %s.", data.suggestions[1].name);
  } else if (q == 1) {
    int w = 0, k = 0;
    for (int i = 0; i < data.kitchenCount && k < 4; ++i) {
      const KitchenItem &it = data.kitchen[i];
      if (it.daysLeft > 3) break;
      char e[16];
      expiryLabel(e, sizeof e, it.daysLeft);
      w += snprintf(o + w, n - w, "%s%s (%s)", k ? ", " : "Use these first: ", it.name, e);
      ++k;
      if (w >= int(n)) break;
    }
    if (!k) snprintf(o, n, data.kitchenLoaded ? "Nothing is about to go off. Nice work!" : "I'm still checking your kitchen.");
    else if (w < int(n)) snprintf(o + w, n - w, ".");
  } else if (q == 2) {
    if (!data.shopCount) { snprintf(o, n, "Your shopping list is empty. Tell me what you need and I'll write it down."); return; }
    int w = snprintf(o, n, "You have %d thing%s on your list: ", data.shopCount, data.shopCount == 1 ? "" : "s");
    for (int i = 0; i < data.shopCount && i < 5 && w < int(n); ++i)
      w += snprintf(o + w, n - w, "%s%s", i ? ", " : "", data.shop[i].name);
    if (w < int(n)) snprintf(o + w, n - w, data.shopCount > 5 ? " and more." : ".");
  } else if (q == 3) {
    if (!data.plannedCount) { snprintf(o, n, "Nothing is planned for today. Want an idea? Ask me what you can cook."); return; }
    int w = snprintf(o, n, "Today: ");
    for (int i = 0; i < data.plannedCount && w < int(n); ++i)
      w += snprintf(o + w, n - w, "%s%s is %s", i ? ", " : "", MEAL_NAMES[data.planned[i].mealType < 5 ? data.planned[i].mealType : 4], data.planned[i].name);
    if (w < int(n)) snprintf(o + w, n - w, ".");
  } else {
    if (data.kcal < 0 || !data.mealsLogged) { snprintf(o, n, "No meals logged yet today. Tell me when you cook and I'll keep track."); return; }
    if (data.kcalTarget > 0)
      snprintf(o, n, "You've had %d of your %d kcal and %d g of protein today.", data.kcal, data.kcalTarget, data.protein);
    else snprintf(o, n, "You've had %d kcal and %d g of protein today.", data.kcal, data.protein);
  }
}

int questionFor(const char *text) {  // typed questions: match a few keywords
  char low[96];
  size_t i = 0;
  for (; text[i] && i + 1 < sizeof low; ++i) low[i] = char(text[i] >= 'A' && text[i] <= 'Z' ? text[i] + 32 : text[i]);
  low[i] = 0;
  const char *keys[][6] = {{"cook", "make", "dinner", "lunch", "recipe", "hungry"},
                           {"expir", "off", "first", "soon", "old", "waste"},
                           {"list", "buy", "shop", "need", "store", "groceries"},
                           {"plan", "today", "schedule", "tonight", "week", "planned"},
                           {"calor", "kcal", "protein", "nutri", "eaten", "doing"}};
  for (int q = 0; q < QUESTION_COUNT; ++q)
    for (const char *k : keys[q])
      if (strstr(low, k)) return q;
  return -1;
}


void showAnswer() {
  answerAt = nowMs();
  playSfx(Sfx::Voice);
  if (view != View::Answer) open(View::Answer);
}

// ---------------- header ----------------
void drawHeader(uint32_t now, uint8_t a) {
  const Theme &t = theme();
  int right = 122;
  int i = nextTimer(now);
  if (i >= 0 && view != View::Timers && view != View::Dial && !(view == View::Top && (page == HOME || page == TIMERS))) {  // the timer that ends first follows you everywhere
    char b[12];
    clock(b, sizeof b, timerLeft(timers[i], now));
    int w = textWidth(FONT_SMALL, b) + 12;
    fillRoundRect(right - w + 2, 6, w, 15, 7, page == COOK ? COBALT : PINK, a);
    textCentered(FONT_SMALL, right + 2 - w / 2, 17, b, WHITE, a);
    right -= w + 3;
  } else if (view == View::Top || data.link != Link::Online) {  // only speaks up when something is wrong
    if (data.link != Link::Online) fillCircle(121, 12, 3, data.link == Link::Connecting ? t.accent : page == COOK ? COBALT : PINK, uint8_t(150 + 100 * sinf(now / 260.f)));
    right -= 8;
  }
  if (view == View::Top) return;
  if (sel < 0) {
    fillRoundRect(34, 4, 52, 19, 9, WHITE, a);
    drawMask(ICON_BACK, 40, 9, COBALT, a);
    text(FONT_LABEL, 52, 17, "Back", COBALT, a);
  } else label(FONT_HEAD, 36, 18, right - 36, title(), t.ink, a);
}

void drawToast(uint32_t now) {
  if (volumeUntil && int32_t(volumeUntil - now) > 0 && view != View::Volume) {
    float in = clamp01((volumeUntil - now) / 160.f);
    int y = int(6 - 30 * (1 - in));
    fillRoundRect(35, y - 3, 90, 22, 11, INK);
    drawMask(ICON_SPEAKER, 42, y + 1, LEMON);
    for (int i = 0; i < 10; ++i) fillRoundRect(60 + i * 6, y + 9 - i / 2, 4, 4 + i / 2, 1, i < data.settings.volume ? LEMON : GREY);
    return;
  }
  if (!toast[0] || int32_t(now - toastStart) < 0 || int32_t(now - toastUntil) >= 0) return;
  float in = easeOut((now - toastStart) / 260.f) * clamp01((toastUntil - now) / 180.f);
  int w = textWidth(FONT_LABEL, toast) + 22, y = int(6 - 30 * (1 - in));  // at the top, so it never hides a button
  if (w > 124) w = 124;
  int x = view == View::Top || w > 92 ? 64 - w / 2 : 80 - w / 2;
  fillRoundRect(x, y, w, 20, 10, INK);
  textFit(FONT_LABEL, x + 11, y + 14, w - 20, toast, WHITE);
}

// ---------------- talking to Remi ----------------
void startTalk(bool handsFree) {
  if (data.voice == Voice::Off) { if (view != View::Questions) { jump(MORE); open(View::More); open(View::Questions); } return; }
  uint32_t now = nowMs();
  if (!talking) talkAt = now;
  talking = true; talkActed = false; talkTop = 0; talkQuietAt = now;
  resting = false;
  voiceStart(handsFree);
}
void closeTalk() {
  if (!talking) return;
  talking = false;
  voiceCancel();
  viewAt = nowMs(); viewDir = 0;
  linesKey = 0;
}

void speech(const char *s, float progress, bool follow) {  // Remi above, his words below, following his voice
  int n = layout(s, 116), last = n > 4 ? n - 4 : 0;
  if (follow) talkTop = int(progress * n) - 1;
  if (talkTop > last) talkTop = last;
  if (talkTop < 0) talkTop = 0;
  for (int i = 0; i < 4; ++i) drawLine(talkTop + i, 6, 116, 99 + i * 17, WHITE, 255);
  if (n > 4)
    for (int i = 0; i < 2; ++i) if (i ? talkTop < last : talkTop > 0) fillCircle(124, i ? 154 : 90, 2, LEMON, 200);
}

void drawTalk(uint32_t now) {
  float r = 190 * easeInOut((now - talkAt) / 380.f);
  if (r > 188) fill(COBALT); else fillCircle(remi::x(), remi::y(), r, COBALT);
  if (now - talkAt < 200) return;
  if (view == View::Answer && !talking) return;
  Voice v = data.voice;
  if (v == Voice::Listening) {
    for (int i = 0; i < 3; ++i) {  // rings that swell with your voice
      float p = fmodf(now / 1300.f + i / 3.f, 1.f);
      gfx::ring(64, 56, 34 + p * 30 * (.4f + data.voiceLevel), 2, LEMON, uint8_t(170 * (1 - p) * (.35f + .65f * data.voiceLevel)));
    }
    textCentered(FONT_TITLE, 64, 121, "I'm all ears", WHITE);
    for (int i = 0; i < 15; ++i) {
      float shape = 1 - abs(i - 7) / 9.f;
      int h = 3 + int(20 * data.voiceLevel * shape * (.45f + .55f * fabsf(sinf(now * .011f + i * .9f))));
      fillRoundRect(20 + i * 6, 140 - h / 2, 4, h, 2, LEMON);
    }
  } else if (v == Voice::Thinking) {
    textCentered(FONT_TITLE, 64, 121, "Hmm, let me see", WHITE);
    dots(142, now, LEMON, 255);
  } else if (v == Voice::Failed || v == Voice::NeedsKey) {
    layout(data.voiceError[0] ? data.voiceError : "To chat, add a Gemini key: More, then Phone setup", 112);
    for (int i = 0; i < 4; ++i) drawLine(i, 8, 112, 104 + i * 16, WHITE, 255);
  } else if (data.voiceReply[0]) speech(data.voiceReply, data.voiceProgress, v == Voice::Speaking);
}

void tickTalk(uint32_t now) {
  Voice v = data.voice;
  if (v == Voice::Listening && talkState != v && !talking) {  // "Hey Remi" woke him
    talking = true; talkActed = false; talkAt = now; talkTop = 0; resting = false; lastInputMs = now;
  }
  if (v != talkState) {
    if (v == Voice::Listening) { playSfx(Sfx::Listen); remi::hop(.6f); }
    if (v == Voice::Thinking) playSfx(Sfx::Sent);
    if (v == Voice::Failed) { playSfx(Sfx::Error); remi::feel(Mood::Worried, 1500); }
    talkState = v;
    talkQuietAt = now;
  }
  if (!talking) return;
  lastInputMs = now;
  bool quiet = v == Voice::Idle || v == Voice::Failed || v == Voice::NeedsKey;
  uint32_t linger = talkActed || (v == Voice::Idle && !data.voiceReply[0]) ? 500 : 7000;
  if (quiet && now - talkQuietAt > linger) closeTalk();
}

// ---------------- where Remi stands, and how he feels ----------------
void direct(uint32_t now) {
  using remi::Act;
  static const Act ACTS[PAGE_COUNT] = {Act::None, Act::Stir, Act::Point, Act::Show, Act::None, Act::Catch, Act::None};
  remi::act(view == View::Feed && !game.over ? Act::Catch : view == View::Top && !talking && ring < 0 && !resting ? ACTS[page] : Act::None);
  if (ring >= 0) { remi::go(64, 84, .13f, true); remi::base(Mood::Excited); return; }
  if (talking || view == View::Answer) {
    Voice v = data.voice;
    bool words = talking ? v == Voice::Speaking || (v != Voice::Listening && v != Voice::Thinking) : true;
    remi::go(64, words ? 38 : 56, words ? .105f : .13f, true);
    if (!talking) {
      bool on = data.ask != Job::Working && now - answerAt < 2200;
      remi::base(data.ask == Job::Working ? Mood::Thinking : on ? Mood::Talking : Mood::Happy);
      remi::mouth(on ? .3f + .7f * fabsf(sinf(now / 70.f)) : 0);
      return;
    }
    remi::base(v == Voice::Listening ? Mood::Listening : v == Voice::Thinking ? Mood::Thinking : v == Voice::Speaking ? Mood::Talking
               : v == Voice::Idle ? Mood::Happy : Mood::Worried);
    remi::mouth(data.voiceLevel);
    return;
  }
  if (view == View::Lid) {
    remi::go(64, lid.over ? 104 : LY, lid.over ? .095f : .19f, lid.over);
    if (lid.over) remi::base(lids.won ? Mood::Love : Mood::Happy); else if (lids.paused) remi::base(Mood::Calm);
    return;
  }
  if (view == View::Feed) {
    if (game.over) { remi::go(64, 94, .1f, true); remi::base(game.record ? Mood::Love : Mood::Happy); }
    else remi::go(game.target, 116, .095f, true);
    return;
  }
  if (view == View::Finished || view == View::Working) {
    remi::go(64, view == View::Finished ? 74 : 80, .13f, true);
    remi::base(view == View::Finished ? Mood::Love : Mood::Thinking);
    return;
  }
  if (view == View::Dress || view == View::PlayMenu) remi::base(Mood::Happy);
  else if (view == View::Steps) remi::base(Mood::Focused);
  else if (view == View::Finder) remi::base(Mood::Surprised);
  else if (view == View::Volume) remi::base(data.settings.volume > 8 ? Mood::Surprised : data.settings.volume ? Mood::Happy : Mood::Asleep);
  else remi::base(sel < 0 ? Mood::Wink : Mood::Calm);
  if (view != View::Top) { remi::go(18, 14, .155f, false); return; }
  static const struct { float x, y, s; Mood m; } SPOT[PAGE_COUNT] = {
      {67, 103, .15f, Mood::Calm}, {88, 112, .125f, Mood::Happy}, {44, 112, .125f, Mood::Calm}, {88, 112, .125f, Mood::Calm},
      {64, 101, .098f, Mood::Focused}, {64, 108, .125f, Mood::Excited}, {44, 112, .125f, Mood::Calm}};
  remi::go(SPOT[page].x, SPOT[page].y, SPOT[page].s, true);
  remi::base(page == HOME && isNight() ? resting ? Mood::Asleep : Mood::Sleepy : page == KITCHEN && data.useFirst > 2 ? Mood::Worried : SPOT[page].m);
}

void antics(uint32_t now) {  // left alone, he keeps himself busy
  if (!resting || isNight() || now < anticAt) return;
  static uint32_t n = 0;
  switch ((n++ * 5 + 2) % 8) {
    case 0: remi::wave(); remi::feel(Mood::Happy, 1300); break;
    case 1: remi::look(-1, -.3f, 1300); break;
    case 2: remi::hop(.8f); break;
    case 3: remi::feel(Mood::Sleepy, 1800); break;
    case 4: remi::look(1, .2f, 1300); break;
    case 5: remi::feel(Mood::Wink, 800); break;
    case 6: remi::feel(Mood::Surprised, 700); remi::look(0, -1, 700); break;
    default: remi::feel(Mood::Love, 1500); break;
  }
  anticAt = now + 6000 + now % 5000;
}

// ---------------- background events ----------------
void tick(uint32_t now) {
  for (int i = 0; i < MAX_TIMERS; ++i)
    if (ring < 0 && timers[i].on && !timers[i].paused && timerLeft(timers[i], now) == 0) {
      ring = i; ringAt = ringNext = now; resting = false; colorTest = false;
      if (talking) closeTalk();
    }
  if (ring >= 0 && int32_t(now - ringNext) >= 0 && now - ringAt < RING_SOUND_MS) { playSfx(Sfx::Alarm); remi::hop(1.1f); ringNext = now + 1700; }
  if (ring >= 0) lastInputMs = now;
  if (view == View::Working && waiting.job) {
    lockData();
    Job j = *waiting.job;
    if (j == Job::Done || j == Job::Failed) *waiting.job = Job::Idle;
    unlockData();
    if (j == Job::Done) {
      pop(waiting.pops);
      showToast(waiting.good);
      playSfx(Sfx::Success);
      award(waiting.points);
      if (view == View::Kitchen && !data.kitchenCount) toTop();
      if (isList(view) && sel >= rowCount()) sel = rowCount() > 0 ? rowCount() - 1 : 0;
    } else if (j == Job::Failed) { pop(); showToast(waiting.bad); playSfx(Sfx::Error); remi::feel(Mood::Worried, 1800); }
  }
  if (snapAt && (view != View::Finder || data.scan == Job::Working)) snapAt = 0;  // left the page, or a phone photo came first
  if (snapAt && int32_t(now - snapAt) >= 0) {
    snapAt = 0;
    lockData(); data.scan = Job::Working; data.scanShot = false; unlockData();
    awaitingShot = true;
    backendRequest(Request::Scan, data.scanMode);
  }
  if (awaitingShot && (data.scanShot || data.scan != Job::Working)) {
    awaitingShot = false;
    if (data.scanShot && view == View::Finder) playSfx(Sfx::Check);
  }
  if (view == View::Finder && (data.scan == Job::Done || data.scan == Job::Failed)) {
    bool ok = data.scan == Job::Done;
    data.scan = Job::Idle;
    if (ok) { open(View::Result); playSfx(Sfx::Success); remi::feel(Mood::Happy, 1200); }
    else { playSfx(Sfx::Error); showToast("I couldn't read that"); remi::feel(Mood::Worried, 1500); }
  }
  if (view == View::Recipe && data.recipe == Job::Failed) { data.recipe = Job::Idle; pop(); playSfx(Sfx::Error); showToast("I can't open that one"); }
  if (view == View::Answer && data.ask != Job::Working && data.ask != Job::Idle) {
    if (data.ask == Job::Done) snprintf(answer, sizeof answer, "%s", data.askReply);  // Failed: the local answer stays
    data.ask = Job::Idle;
    showAnswer();
  }
  if (view == View::Feed) tickGame(now);
  if (view == View::Lid) tickLid(now);
  if (!welcomed && data.link == Link::Setup && !data.kitchenLoaded) {  // a brand new Remi shows how to set him up
    welcomed = true;
    if (view == View::Top) { showPage(MORE, 0); open(View::More, 2); open(View::Connect); }
  }
  bool stays = view == View::Steps || view == View::Recipe || view == View::Feed || lidOn() || view == View::Working || view == View::Update || view == View::Connect;
  if (!resting && !stays && now - lastInputMs > REST_AFTER_MS) {
    if (view != View::Top || page != HOME) jump(HOME);
    resting = true;
    anticAt = now + 4000;
  }
  antics(now);
}

void describeScreen(uint32_t now) {  // for the assistant's look_at_screen tool
  static uint32_t at = 0;
  if (now - at < 700) return;
  at = now;
  char *o = data.screenText;
  size_t n = sizeof data.screenText;
  int w = 0;
  if (view == View::Steps) w = snprintf(o, n, "Cooking %s, step %d of %d: %s ", data.recipeName, step + 1, data.stepCount, data.steps[step].text);
  else if (view == View::Recipe) w = snprintf(o, n, "The recipe %s is open but not started. ", data.recipeName);
  else w = snprintf(o, n, "Showing %s. ", view == View::Top ? PAGE_NAMES[page] : title());
  for (int i = 0; i < MAX_TIMERS && w < int(n); ++i)
    if (timers[i].on) w += snprintf(o + w, n - w, "Timer '%s': %u seconds left%s. ", timers[i].label, unsigned(timerLeft(timers[i], now) / 1000), timers[i].paused ? " (paused)" : "");
}

// ---------------- pressing ----------------
void nextStep() {
  if (stepPart + 1 < stepParts()) { ++stepPart; playSfx(Sfx::Tick, step + 2); }
  else if (step + 1 < data.stepCount) { ++step; stepPart = 0; viewAt = nowMs(); viewDir = 1; playSfx(Sfx::Page, step); remi::feel(Mood::Happy, 500); }
  else { open(View::Finished); playSfx(Sfx::Success); }
}
bool previousStep() {
  if (stepPart > 0) --stepPart;
  else if (step > 0) { --step; stepPart = stepParts() - 1; viewAt = nowMs(); viewDir = -1; }
  else return false;
  playSfx(Sfx::Tick, step);
  return true;
}
void beginCooking() { step = stepPart = 0; open(View::Steps); playSfx(Sfx::Select); }

void choose() {  // press on a list row
  int i = sel;
  switch (view) {
    case View::Today: if (!i) { refreshAsked = nowMs(); backendRequest(Request::Refresh); showToast("Checking for news"); playSfx(Sfx::Select); return; } openRecipe(data.planned[i - 1].recipeId); break;
    case View::Ideas: openRecipe(data.suggestions[i].id); break;
    case View::Kitchen: foodSel = i; open(View::Food); break;
    case View::Food: {
      lockData(); data.kitchenAction = Job::Working; unlockData();
      backendRequest(i ? Request::KitchenToss : Request::KitchenUse, foodSel);
      wait(&data.kitchenAction, i ? "Bye bye" : "Nom nom", i ? "Off the shelf" : "Nicely used!", "I couldn't save that", i ? 0 : 1, 2);
      break;
    }
    case View::Shop:
      if (i < data.shopCount) {
        lockData();
        bool on = data.shop[i].checked = !data.shop[i].checked;
        unlockData();
        playSfx(on ? Sfx::Check : Sfx::Uncheck);
        if (on) remi::feel(Mood::Happy, 700);
        return;
      }
      if (!checkedCount()) { playSfx(Sfx::Edge); return; }
      lockData(); data.putAway = Job::Working; unlockData();
      backendRequest(Request::PutAway);
      wait(&data.putAway, "Putting it away", "All put away!", "I couldn't save that", 2, 1);
      break;
    case View::Pick:
      lockData(); data.addItem = Job::Working; unlockData();
      backendRequest(Request::AddToList, i);
      wait(&data.addItem, "Writing it down", "It's on your list", "I couldn't add it", 0, 2);
      break;
    case View::Timers:
      timerSel = timerAt(i);
      if (timerSel < 0) { dial = 5; open(View::Dial); } else open(View::TimerMenu);
      break;
    case View::TimerMenu: {
      Timer &t = timers[timerSel];
      uint32_t now = nowMs();
      if (i == 0) { if (t.paused) { t.end = now + t.left; t.paused = false; } else { t.left = timerLeft(t, now); t.paused = true; } }
      if (i == 1) { if (t.paused) t.left += 60000; else t.end += 60000; t.total += 60000; playSfx(Sfx::Dial, 8); return; }
      if (i == 2) t.on = false;
      pop();
      if (sel >= rowCount()) sel = rowCount() - 1;
      break;
    }
    case View::PlayMenu:
      if (i == 0) { startGame(); open(View::Feed); }
      if (i == 1) { startLid(); open(View::Lid); }
      if (i == 2) open(View::Dress, data.settings.outfit);
      if (i == 3) { remi::feel(Mood::Love, 1800); remi::hop(); playSfx(Sfx::Love); return; }
      break;
    case View::Dress:
      if (!unlocked(i)) { playSfx(Sfx::Edge); remi::feel(Mood::Worried, 700); return; }
      data.settings.outfit = uint8_t(i);
      remi::outfit(i); saveSettings();
      remi::feel(Mood::Love, 1200); remi::hop();
      playSfx(Sfx::Check);
      return;
    case View::More:
      if (i == 0) open(View::Scan, data.scanMode & 3);
      if (i == 1) open(View::Questions);
      if (i == 2) open(View::Connect);
      if (i == 3) open(View::Volume);
      if (i == 4) { data.settings.wake = !data.settings.wake; saveSettings(); playSfx(data.settings.wake ? Sfx::Check : Sfx::Uncheck); return; }
      if (i == 5) { backendRequest(Request::AllowUpdate); open(View::Update); }
      if (i == 6) open(View::About);
      break;
    case View::Scan: data.scanMode = uint8_t(i); open(View::Finder); break;
    case View::Questions: answerQuestion(i); showAnswer(); return;
    default: return;
  }
  playSfx(Sfx::Select);
}

void goBack() {
  if (view == View::Top) {
    if (page != HOME) { showPage(HOME, 0); playSfx(Sfx::Back); } else playSfx(Sfx::Edge);
    return;
  }
  if (view == View::Working) return;  // it finishes by itself in a moment
  if (view == View::Update) backendRequest(Request::AllowUpdate, -1);
  int n = view == View::Finished ? 3 : 1;
  linesKey = 0;
  pop(n);
  playSfx(Sfx::Back);
}

void pressTop() {
  static const View INTO[PAGE_COUNT] = {View::Today, View::Ideas, View::Kitchen, View::Shop, View::Timers, View::PlayMenu, View::More};
  if (page == TIMERS && !timerCount()) { dial = 5; open(View::Dial); }  // nothing to list: straight to the dial
  else if (page == SHOP && !data.shopCount) { showToast("Your list is empty"); playSfx(Sfx::Edge); remi::hop(.5f); return; }
  else open(INTO[page]);
  playSfx(Sfx::Select);
}

void press(uint32_t now) {
  if (view == View::Top) { pressTop(); return; }
  if (sel < 0) { goBack(); return; }
  if (isList(view)) { if (rowCount()) choose(); else goBack(); return; }
  switch (view) {
    case View::Recipe: if (data.recipe == Job::Done && data.stepCount > 0) beginCooking(); break;
    case View::Steps: {
      int k = stepTimer(), mins = data.steps[step].minutes;
      char name[28];
      snprintf(name, sizeof name, "Step %d", step + 1);
      if (k >= 0) { timers[k].on = false; playSfx(Sfx::Uncheck); showToast("Timer stopped"); }
      else if (mins > 0) startTimer(uint32_t(mins) * 60, name);
      else playSfx(Sfx::Edge);
      break;
    }
    case View::Finished:
      lockData(); data.cooked = Job::Working; unlockData();
      backendRequest(Request::CookedIt);
      wait(&data.cooked, "Telling the kitchen", "Well cooked, chef!", "I couldn't log it", 5, 4);
      playSfx(Sfx::Select);
      break;
    case View::Dial:
      if (!int(dial)) { goBack(); break; }
      if (startTimer(uint32_t(dial) * 60, "")) pop();
      break;
    case View::Feed: if (game.over) { startGame(); playSfx(Sfx::Select); } else goBack(); break;
    case View::Lid:
      if (lidOn()) lidEvents(lid.press(), now);
      else if (lids.paused) { lids.paused = false; lastFrameMs = now; playSfx(Sfx::Select); }
      else if (now - lids.endAt > LID_AGAIN_MS) { startLid(); playSfx(Sfx::Select); }
      break;
    case View::Finder:
      if (snapAt) break;
      if (data.hasCamera && data.scan != Job::Working) {
        snapAt = (now + SNAP_WAIT_MS) | 1;  // tick() takes the photo; never 0
        playSfx(Sfx::TimerStart);
      } else playSfx(Sfx::Edge);
      break;
    case View::Result:
      if (!data.scanAction) { pop(); playSfx(Sfx::Select); break; }
      lockData(); data.scanApply = Job::Working; unlockData();
      backendRequest(Request::ScanApply);
      wait(&data.scanApply, "Writing it down", data.scanAction == 2 ? "It's on your list" : "In the kitchen!", "I couldn't save that", 1, 3);
      playSfx(Sfx::Select);
      break;
    case View::Working: break;
    default: goBack(); break;
  }
}

void turn(int dir, uint32_t now) {
  // A fast spin makes him dizzy, which is half the fun of a knob.
  quickTurns = now - turnsAt < 95 ? quickTurns + 1 : 0;
  turnsAt = now;
  if (quickTurns == 16 && view != View::Feed && view != View::Lid && view != View::Dial && view != View::Volume) { remi::feel(Mood::Dizzy, 1800); playSfx(Sfx::Dizzy); }
  remi::look(float(dir), 0);
  if (view == View::Top) {
    showPage((page + dir + PAGE_COUNT) % PAGE_COUNT, dir);
    playSfx(Sfx::Page, page);
    return;
  }
  focusAt = now;
  if (view == View::Volume) { setVolumeLevel(data.settings.volume + dir); volumeUntil = 0; return; }
  if (view == View::Dial) {
    int stepBy = now - dialAt < 60 ? 5 : 1;
    dialAt = now;
    float was = dial;
    dial = fmaxf(0, fminf(180, dial + dir * stepBy));
    playSfx(dial == was ? Sfx::Edge : Sfx::Dial, int(dial) / 4);
    return;
  }
  if (view == View::Feed && !game.over) { game.target = fmaxf(16, fminf(112, game.target + dir * 13)); playSfx(Sfx::Hop, int(game.target) / 12); return; }
  if (lidOn()) { lid.turn(dir); return; }
  if (view == View::Steps) {
    if (sel < 0) { if (dir > 0) { sel = 0; playSfx(Sfx::Tick); } else playSfx(Sfx::Edge); return; }
    if (dir > 0) nextStep();
    else if (!previousStep()) { sel = -1; playSfx(Sfx::Tick); }
    return;
  }
  if (view == View::Answer) { talkTop += dir; return; }
  int last = isList(view) && rowCount() ? rowCount() - 1 : 0, to = sel + dir;
  if (to < -1 || to > last) { playSfx(Sfx::Edge); remi::hop(.35f); return; }
  sel = to;
  playSfx(Sfx::Tick, sel + 1);
}

bool starts(const char *s, const char *with, const char **rest) {
  size_t n = strlen(with);
  if (strncmp(s, with, n)) return false;
  *rest = s + n;
  return true;
}

}  // namespace

void begin() {
  bootMs = nowMs();
  intro = true;
  bootFrame = 0;
  bootCue = 0;
  page = HOME; pageTurns = 0; pagePos = Tween();
  view = View::Top; depth = 0; sel = 0;
  talking = resting = welcomed = false;
  ring = -1;
  for (auto &t : timers) t.on = false;
  talkState = data.voice;
  remi::outfit(data.settings.outfit);
  remi::place(18, 14, .155f, false);  // where the boot animation leaves his face
}

bool inIntro() { return intro; }
void toggleColorTest() { colorTest = !colorTest; }
bool unlocked(int outfit) { return outfit == CROWN ? data.settings.lidMedal == 3 : outfit < level(); }
bool pressAtOnce() { return lidOn() && !talking && ring < 0; }
bool cooking() { return view == View::Steps && !talking && ring < 0; }
bool ringing() { return ring >= 0; }

namespace {
void arrive() {  // something came from outside: skip the boot, wake up
  uint32_t now = nowMs();
  if (intro) bootMs = now - (UI_APPEAR_AT + UI_APPEAR_MS);
  resting = false;
  lastInputMs = now;
}
}  // namespace

void showRecipe(const char *recipeId) { arrive(); talkActed = true; openRecipe(recipeId); }

void photoArrived(int scanMode) {  // the phone remote sent a photo; the backend task is already reading it
  arrive();
  data.scanMode = uint8_t(scanMode & 3);
  if (view == View::Finder) return;
  jump(MORE);
  open(View::More); open(View::Scan, scanMode & 3); open(View::Finder);
}

void textInput(TextKind kind, const char *text) {
  arrive();
  if (kind == TextKind::Add) {
    talkActed = true;
    lockData();
    snprintf(data.pickQuery, sizeof data.pickQuery, "%s", text);
    data.pickCount = 0;
    data.search = Job::Working;
    unlockData();
    backendRequest(Request::SearchFoods);
    jump(SHOP);
    if (data.shopCount) open(View::Shop);
    else open(View::Pick);
    if (view != View::Pick) open(View::Pick);
    playSfx(Sfx::Sent);
    return;
  }
  int q = questionFor(text);
  if (q < 0) snprintf(answer, sizeof answer, "I can tell you what to cook, what to use first, what's on your list, today's plan and how you're doing.");
  else answerQuestion(q);  // shown if the AI isn't reachable
  lockData();
  snprintf(data.askQuestion, sizeof data.askQuestion, "%s", text);
  data.ask = Job::Working;
  unlockData();
  backendRequest(Request::Ask);
  if (view != View::Answer) open(View::Answer);
  playSfx(Sfx::Sent);
}

void notify(const char *msg) {
  showToast(msg);
  toastStart = nowMs() + 6500;  // after the boot
  toastUntil = toastStart + 8000;
}

bool command(const char *cmd) {
  arrive();
  const char *rest = "";
  bool ok = true;
  talkActed = true;
  if (ring >= 0 && !strcmp(cmd, "stop")) stopRinging(0);
  else if (!strcmp(cmd, "stop")) closeTalk();
  else if (!strcmp(cmd, "next")) { if (view == View::Steps) nextStep(); else if (view == View::Recipe && data.recipe == Job::Done) beginCooking(); else ok = false; }
  else if (!strcmp(cmd, "previous")) ok = view == View::Steps && previousStep();
  else if (!strcmp(cmd, "back")) goBack();
  else if (!strcmp(cmd, "home")) { jump(HOME); playSfx(Sfx::Back); }
  else if (!strcmp(cmd, "steptimer")) { int m = view == View::Steps ? data.steps[step].minutes : 0; char b[28]; snprintf(b, sizeof b, "Step %d", step + 1); ok = m > 0 && stepTimer() < 0 && startTimer(uint32_t(m) * 60, b); }
  else if (!strcmp(cmd, "cancel timers")) { for (auto &t : timers) t.on = false; ring = -1; playSfx(Sfx::Uncheck); showToast("Timers cancelled"); }
  else if (!strcmp(cmd, "play")) { jump(PLAY); open(View::PlayMenu); startGame(); open(View::Feed); }
  else if (!strcmp(cmd, "play pot lid")) { jump(PLAY); open(View::PlayMenu, 1); startLid(); open(View::Lid); }
  else if (!strcmp(cmd, "louder")) setVolumeLevel(data.settings.volume + 2);
  else if (!strcmp(cmd, "quieter")) setVolumeLevel(data.settings.volume - 2);
  else if (starts(cmd, "volume ", &rest)) setVolumeLevel(atoi(rest));
  else if (starts(cmd, "timer ", &rest)) {
    char *name = nullptr;
    long s = strtol(rest, &name, 10);
    while (name && *name == ' ') ++name;
    ok = s > 0 && startTimer(uint32_t(s), name);
    if (ok) showToast("Timer started");
  } else if (starts(cmd, "ask ", &rest)) { int q = atoi(rest); if (q >= 0 && q < QUESTION_COUNT) { if (talking) closeTalk(); answerQuestion(q); showAnswer(); } }
  else if (starts(cmd, "food ", &rest)) {  // opens it; you confirm with the knob
    ok = false;
    for (int i = 0; i < data.kitchenCount && !ok; ++i)
      if (!strcmp(data.kitchen[i].foodId, rest)) { jump(KITCHEN); open(View::Kitchen, i); foodSel = i; open(View::Food); ok = true; }
  } else if (starts(cmd, "open ", &rest)) {
    static const char *const NAMES[PAGE_COUNT] = {"home", "cook", "kitchen", "shopping", "timers", "play", "more"};
    ok = false;
    for (int p = 0; p < PAGE_COUNT; ++p)
      if (!strcmp(rest, NAMES[p])) { jump(p); if (p && !(p == SHOP && !data.shopCount) && p != TIMERS) pressTop(); else playSfx(Sfx::Page, p); ok = true; }
  } else ok = false;
  if (!ok) talkActed = false;
  return ok;
}

void input(Input in) {
  uint32_t now = nowMs();
  if (intro) {  // a press skips the intro
    if (in == Input::Press || in == Input::Back) {
      bootMs = now - (UI_APPEAR_AT + UI_APPEAR_MS);
      playSfx(Sfx::Hush);  // cut the boot music short with the animation
    }
    return;
  }
  bool wasResting = resting;
  lastInputMs = now;
  resting = false;
  int dir = in == Input::Right ? 1 : in == Input::Left ? -1 : 0;
  if (dir) remi::turnKnob(dir);
  if (in == Input::VolumeUp || in == Input::VolumeDown) { setVolumeLevel(data.settings.volume + (in == Input::VolumeUp ? 1 : -1)); return; }
  if (ring >= 0) {
    if (dir > 0) stopRinging(60000);
    else if (!dir && in != Input::TalkEnd) stopRinging(0);
    return;
  }
  if (in == Input::TalkStart && view == View::Lid) { pauseLid(); return; }  // holding the knob is a break here, not a chat
  if (in == Input::TalkStart) { startTalk(false); return; }
  if (in == Input::TalkEnd) { if (talking) voiceFinish(); return; }
  if (talking) {
    Voice v = data.voice;
    if (dir) { if (v == Voice::Idle) { talkTop += dir; talkQuietAt = now; } return; }
    if (in == Input::Press && v == Voice::Listening) { voiceFinish(); return; }
    closeTalk();
    playSfx(Sfx::Back);
    return;
  }
  if (wasResting) {  // the first touch wakes him up
    remi::feel(isNight() ? Mood::Sleepy : Mood::Happy, 1300);
    if (!isNight()) remi::wave();
    remi::hop();
    playSfx(isNight() ? Sfx::Yawn : Sfx::Hello);
    if (!dir) return;
  }
  if (dir) turn(dir, now);
  else if (in == Input::Back) goBack();
  else press(now);
}

bool lively() { return talking || ring >= 0 || view == View::Feed || lidOn() || nowMs() - lastInputMs < 4000; }

void render() {
  uint32_t now = nowMs(), t = now - bootMs;
  if (intro) {
    uint32_t f = t * BOOT_FPS / 1000;
    if (f >= BOOT_FRAME_COUNT) f = BOOT_FRAME_COUNT - 1;
    while (bootCue < sizeof BOOT_CUES / sizeof BOOT_CUES[0] && BOOT_CUES[bootCue].frame <= f && t < UI_APPEAR_AT)
      playSfx(BOOT_CUES[bootCue++].sound);
    if (t < UI_APPEAR_AT) {
      while (bootFrame <= f) decodeBootFrame(bootFrame++);
      lastFrameMs = now;
      return;
    }
    intro = false;  // his face leaves the corner and grows into the whole of him
    lastInputMs = now;
    viewAt = now;
    viewDir = 0;
    remi::feel(Mood::Happy, 1500);
    remi::wave();
  }
  lockData();
  tickTalk(now);
  unlockData();
  tick(now);
  if (colorTest) { drawColorTest(); lastFrameMs = now; return; }
  lockData();
  direct(now);
  remi::update(now);
  setOrigin(0, 0);
  setClip();
  uint16_t bg = pageBg(page);
  bool covered = (talking && now - talkAt > 400) || view == View::Answer || ring >= 0 || view == View::Feed || view == View::Lid;
  if (view == View::Feed) { gameView(now); bg = BG; }
  if (view == View::Lid) { lidView(now); bg = COBALT; }
  if (!covered) {
    float in = easeOut(float(now - viewAt) / VIEW_MS), up = easeOut(float(now - sheetAt) / (VIEW_MS + 60));
    uint8_t a = uint8_t(255 * in);
    int dx = int(viewDir * 34 * (1 - in));
    if (view == View::Top) {
      drawPages(now, 255);
      if (sheetAt && up < 1) fillRoundRect(0, 27 + int(140 * up), W, 160, 15, WHITE);  // the sheet drops away
    } else {
      fill(bg);
      if (view == View::Dial) dialView(now, a);
      else if (view == View::Working || view == View::Finished) {
        bool done = view == View::Finished;
        fill(done ? BG : bg);
        if (done) confetti(now, viewAt, 255);
        uint16_t ink = done ? INK : theme().ink;
        textCentered(done ? FONT_BIG : FONT_TITLE, 64, 26, done ? "Bon appetit!" : waiting.text, ink, a);
        if (done) pill(64, 134, sel < 0 ? "Skip" : "I cooked it", COBALT, WHITE, a);
        else dots(145, now, theme().accent, a);
      } else {
        int y = 27 + int(140 * (1 - (depth == 1 ? up : 1)));
        fillRoundRect(0, y, W, 160, 15, WHITE);
        setOrigin(0, y - 27);
        if (isList(view)) { if (rowCount()) drawList(now, a, dx); else emptyList(now, a); }
        else if (view == View::Recipe) recipeView(a, now, dx);
        else if (view == View::Steps) stepsView(a, now, dx);
        else if (view == View::Finder) finderView(now, a);
        else if (view == View::Result) resultView(a);
        else if (view == View::Connect) connectView(a, now);
        else if (view == View::Volume) volumeView(now, a);
        else if (view == View::Update) updateView(a, now);
        else if (view == View::About) aboutView(a);
        setOrigin(0, 0);
        setClip();
      }
    }
    if (view != View::Working && view != View::Finished) drawHeader(now, 255);
  }
  if (view == View::Answer && !talking) {
    fill(COBALT);
    if (data.ask == Job::Working) { textCentered(FONT_TITLE, 64, 121, "Hmm, let me see", WHITE); dots(142, now, LEMON, 255); }
    else speech(answer, fminf(1, (now - answerAt) / 5000.f), now - answerAt < 5000);
    bg = COBALT;
  }
  if (talking) { drawTalk(now); bg = COBALT; }
  if (ring >= 0) {
    float beat = .5f + .5f * sinf(now / 170.f);
    fill(PINK);
    for (int i = 0; i < 3; ++i) gfx::ring(64, 84, 42 + i * 17 + beat * 6, 3, WHITE, uint8_t(110 - i * 30));
    int w = wide(timers[ring].label) ? 112 : textWidth(FONT_TITLE, timers[ring].label);
    label(FONT_TITLE, w < 112 ? 64 - w / 2 : 8, 22, 112, timers[ring].label, WHITE, 255);
    textCentered(FONT_LABEL, 64, 144, "Press: done", WHITE);
    textCentered(FONT_LABEL, 64, 156, "Turn: +1 minute", WHITE);
    bg = PINK;
  }
  remi::draw(view == View::Finished || view == View::Feed ? BG : bg);
  drawToast(now);
  describeScreen(now);
  unlockData();
  lastFrameMs = now;
}

}  // namespace ui
