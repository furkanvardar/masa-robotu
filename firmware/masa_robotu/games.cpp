// Masa Robotu - Game menu and games (user decisions 2026-12-19 / 2026-12-20)
#include "games.h"
#include "lcd_display.h"
#include "sound.h"
#include "oled_face.h"

char* writeNumber(char* p, int value);    // masa_robotu.ino

#define GAME_COUNT       4
enum Game : uint8_t { G_REFLEX, G_MEMORY, G_HYPNOSIS, G_POTATO };

#define ERROR_BEEP_HZ    200       // "Hile!" (cheat) / wrong key
#define ERROR_BEEP_MS    500

// --- Reflex race ---
// "Hazır ol..." -> random 2-6 s wait -> the eyes jump, beep, "HEMEN BAS!"
// -> the time until OK is pressed is shown in ms. Pressing early: "Hile!" (round over).
// Note: a capital Ş shows as S on the LCD, which is why it says "HEMEN BAS!".
#define REFLEX_WAIT_MIN   2000
#define REFLEX_WAIT_MAX   6000
#define REFLEX_BEEP_HZ    1568
#define REFLEX_BEEP_MS    150
// The NEC signal is decoded ~70 ms after the press; the time is corrected by that
#define REMOTE_DELAY_MS   70

// --- Memory game ---
// User decision (2026-12-19): the directions are written on the LCD
// (Yukarı/Sağ/Sol/Aşağı), each plays a note and the eyes look that way.
// 6 levels with a growing sequence: 1, 2, 4, 6, 8, 10 directions. The player
// repeats them with the arrow keys. Last level: Tebrikler! (congratulations)
#define MEMORY_LEVELS    6
#define MEMORY_MAX_LEN   10
#define MEMORY_GAP_MS    250       // text is cleared so a repeated direction stands apart
static const uint8_t levelLength[MEMORY_LEVELS] PROGMEM = {1, 2, 4, 6, 8, 10};
static const char dir0[] PROGMEM = "Yukarı";
static const char dir1[] PROGMEM = "Sağ";
static const char dir2[] PROGMEM = "Sol";
static const char dir3[] PROGMEM = "Aşağı";
static const char* const dirNames[4] PROGMEM = {dir0, dir1, dir2, dir3};
#define MEMORY_NOTE_MS   400       // note length while showing
#define MEMORY_STEP_MS   650       // time between two notes while showing
#define MEMORY_PAUSE_MS  900       // wait at the start of / between rounds
// Same direction order as the Key enum: Up, Right, Left, Down
static const uint16_t memoryNote[4] PROGMEM = {2093, 1568, 1319, 1047};   // C7 G6 E6 C6
static const int8_t dirX[4] PROGMEM = {0, 1, -1, 0};
static const int8_t dirY[4] PROGMEM = {-1, 0, 0, 1};

// --- Hypnosis ---
// Rings flowing outward in the eyes + a rising and falling "oooo" sound,
// finally "Artık beni çok seviyorsun" is shown and the menu returns.
#define HYPNOSIS_MS      10000
#define HYPNOSIS_END_MS  5000      // how long the final text stays on screen
#define HYPNOSIS_HZ_MIN  300
#define HYPNOSIS_HZ_MAX  900
#define HYPNOSIS_HZ_STEP 75        // frequency change per frame (~150 ms)

// --- Hot potato (user decisions 2026-12-20) ---
// The bomb goes off at a random moment within 10-30 s; the tick-tock speeds up.
// Whoever holds the remote presses OK to pass it (beep + the eyes jump). On
// explosion: "BUM!", a falling sound and the hypnosis rings; then "Kumanda kimde?".
#define POTATO_MIN_MS    10000
#define POTATO_MAX_MS    30000
#define POTATO_BOOM_MS   1800
#define POTATO_TICK_MS   25

enum GameState : uint8_t {
  S_MENU, S_RESULT,
  R_READY, R_NOW,
  M_PAUSE, M_SHOW, M_GAP, M_INPUT,
  H_SPINNING, H_END,
  P_POTATO, P_BOOM
};
static GameState gs = S_MENU;
static uint8_t selected = 0;
static unsigned long timer = 0;
static uint16_t wait = 0;

static uint8_t sequence[MEMORY_MAX_LEN];
static uint8_t length = 0, pos = 0, level = 0;

static uint16_t hypHz = HYPNOSIS_HZ_MIN;
static int8_t hypDir = 1;
static uint8_t hypFrame = 0;
static unsigned long boomTime = 0;

static const char gameName0[] PROGMEM = "  < Refleks >";
static const char gameName1[] PROGMEM = "   < Hafıza >";
static const char gameName2[] PROGMEM = "   < Hipnoz >";
static const char gameName3[] PROGMEM = " <Sıcak patates>";
static const char* const gameNames[GAME_COUNT] PROGMEM = {gameName0, gameName1, gameName2, gameName3};

static void showMenu() {
  gs = S_MENU;
  faceDanceStop();
  lcdPrint(F("    Oyunlar"));
  lcdPrintLine(1, reinterpret_cast<const __FlashStringHelper*>(
                      (const char*)pgm_read_ptr(&gameNames[selected])));
}

static void enterState(GameState s, uint16_t ms) {
  gs = s;
  wait = ms;
  timer = millis();
}

// Result screen: hint on the top row, the given text + an optional number below
static void showResult(const __FlashStringHelper* text, int number, const char* suffix) {
  gs = S_RESULT;
  lcdPrint(F("OK:tekrar #:çık"));
  lcdPrintLine(1, text, 2);
  if (number >= 0) {
    char s[9];
    char* p = writeNumber(s, number);
    while (*suffix) *p++ = *suffix++;
    *p = '\0';
    lcdPrintRam(1, 10, s, 6);
  }
}

static void errorBeep() {
  soundBeep(ERROR_BEEP_HZ, ERROR_BEEP_MS);
}

// ---------------------------------------------------------------- Reflex
static void reflexRound() {
  faceDanceStart();                      // eyes centered and still
  lcdPrint(F("    Refleks\n  Hazır ol..."));
  enterState(R_READY, random(REFLEX_WAIT_MIN, REFLEX_WAIT_MAX + 1));
}

// ---------------------------------------------------------------- Memory
// User decision (2026-12-20): no game name on the top row; status text + level
// (e.g. "Sıra sende!  1/6"), only the directions on the bottom row.
static void memoryTopLine(const __FlashStringHelper* text) {
  lcdPrintLine(0, text);
  char s[4];
  char* p = writeNumber(s, level + 1);
  *p++ = '/'; *p++ = '0' + MEMORY_LEVELS; *p = '\0';
  lcdPrintRam(0, 13, s, 3);
}

static void memoryNewRound() {
  uint8_t target = pgm_read_byte(&levelLength[level]);
  while (length < target) sequence[length++] = random(4);   // earlier directions are kept
  lcdPrint(F(""));
  memoryTopLine(F("Dikkat et..."));
  pos = 0;
  enterState(M_PAUSE, MEMORY_PAUSE_MS);
}

static void memoryDirection(uint8_t d, uint16_t duration) {
  lcdPrintLine(1, reinterpret_cast<const __FlashStringHelper*>(
                      (const char*)pgm_read_ptr(&dirNames[d])), 5);
  faceLook(pgm_read_byte(&dirX[d]), pgm_read_byte(&dirY[d]));
  soundBeep(pgm_read_word(&memoryNote[d]), duration);
}

// ---------------------------------------------------------------- Hypnosis
static void hypnosisStart() {
  lcdPrint(F(" Gözlerime bak\n     ..."));
  hypHz = HYPNOSIS_HZ_MIN;
  hypDir = 1;
  hypFrame = 0;
  enterState(H_SPINNING, HYPNOSIS_MS);
}

// ---------------------------------------------------------------- Hot potato
static void potatoStart() {
  faceDanceStart();
  lcdPrint(F(" Sıcak patates\n     Atın!"));
  hypFrame = 0;
  boomTime = millis() + random(POTATO_MIN_MS, POTATO_MAX_MS + 1);
  enterState(P_POTATO, 0);
}

// ---------------------------------------------------------------- Common
static void startSelectedGame() {
  if (selected == G_REFLEX) reflexRound();
  else if (selected == G_MEMORY) {
    length = 0;
    level = 0;
    memoryNewRound();
  } else if (selected == G_HYPNOSIS) hypnosisStart();
  else potatoStart();
}

void gamesStart() {
  irSetRepeatGuard(200);                 // lets the same direction be pressed quickly
  showMenu();
}

void gamesStop() {
  irSetRepeatGuard(500);
  soundStop();
  faceDanceStop();                       // does nothing unless dancing / hypnosis
}

bool gamesKey(Key k) {
  if (k == KEY_HASH) {                   // exits from anywhere
    gamesStop();
    return true;
  }
  switch (gs) {
    case S_MENU:
      if (k == KEY_RIGHT) selected = (selected + 1) % GAME_COUNT;
      else if (k == KEY_LEFT) selected = (selected + GAME_COUNT - 1) % GAME_COUNT;
      else if (k == KEY_OK) {
        startSelectedGame();
        break;
      }
      showMenu();
      break;
    case S_RESULT:
      if (k == KEY_OK) startSelectedGame();
      break;
    case R_READY:                        // pressed too early
      if (k != KEY_OK) break;
      errorBeep();
      showResult(F("   Hile!"), -1, "");
      break;
    case R_NOW: {
      if (k != KEY_OK) break;
      unsigned long ms = millis() - timer;
      ms = (ms > REMOTE_DELAY_MS) ? ms - REMOTE_DELAY_MS : 0;
      if (ms > 9999) ms = 9999;
      showResult(F("Süre:"), (int)ms, " ms");
      break;
    }
    case M_INPUT: {
      if (k < KEY_UP || k > KEY_DOWN) break;
      uint8_t d = k - KEY_UP;
      if (d != sequence[pos]) {
        errorBeep();
        showResult(F("Seviye:"), level, "");
        break;
      }
      memoryDirection(d, 250);
      if (++pos >= length) {                     // level complete
        if (++level >= MEMORY_LEVELS) {
          soundBeep(2093, 600);
          showResult(F(" Tebrikler! ❤"), -1, "");
        } else memoryNewRound();
      }
      break;
    }
    case P_POTATO:                       // pass: beep + the eyes jump
      if (k != KEY_OK) break;
      soundBeep(REFLEX_BEEP_HZ, 60);
      faceDanceBeat();
      break;
    default:                             // keys are ignored while showing / hypnotizing
      break;
  }
  return false;
}

void gamesUpdate() {
  if (gs == H_SPINNING || gs == P_BOOM) {
    // Rings and sound: one step per frame (drawing takes ~150 ms). On BOOM the
    // sound falls from 1200.
    faceHypnosis(hypFrame++);
    hypHz += hypDir * HYPNOSIS_HZ_STEP;
    if (hypHz >= HYPNOSIS_HZ_MAX) hypDir = -1;
    else if (hypHz <= HYPNOSIS_HZ_MIN) hypDir = 1;
    soundBeep(hypHz, 250);
  }
  if (millis() - timer < wait) return;
  switch (gs) {
    case R_READY:
      gs = R_NOW;
      faceDanceBeat();                   // the eyes first (~90 ms frame), then the signal
      lcdPrintLine(1, F("   HEMEN BAS!"));
      soundBeep(REFLEX_BEEP_HZ, REFLEX_BEEP_MS);
      timer = millis();                  // time is measured from the signal
      wait = 0xFFFF;
      break;
    case M_GAP:
      lcdPrintLine(1, F(""));
      enterState(M_SHOW, MEMORY_GAP_MS);
      break;
    case M_PAUSE:
      enterState(M_SHOW, 0);
      break;
    case M_SHOW:
      if (pos < length) {
        memoryDirection(sequence[pos++], MEMORY_NOTE_MS);
        enterState(M_GAP, MEMORY_STEP_MS - MEMORY_GAP_MS);
      } else {
        pos = 0;
        memoryTopLine(F("Sıra sende!"));
        gs = M_INPUT;
        wait = 0xFFFF;
      }
      break;
    case H_SPINNING:                     // 10 s are over
      soundStop();
      faceDanceStop();
      lcdPrint(F(" Artık beni çok\n seviyorsun ❤"));
      enterState(H_END, HYPNOSIS_END_MS);
      break;
    case H_END:
      showMenu();
      break;
    case P_POTATO: {
      long remaining = (long)(boomTime - millis());
      if (remaining <= 0) {              // BOOM!
        lcdPrint(F("      BUM!\n Kumanda kimde?"));
        hypHz = 1200;
        hypDir = -1;
        hypFrame = 0;
        enterState(P_BOOM, POTATO_BOOM_MS);
        break;
      }
      soundBeep((hypFrame++ & 1) ? 900 : 1200, POTATO_TICK_MS);   // tick / tock
      enterState(P_POTATO, 100 + (remaining >> 5));               // 30 s: ~1 s, near the end ~0.1 s
      break;
    }
    case P_BOOM:
      soundStop();
      faceDanceStop();
      showResult(F("Kumanda kimde?"), -1, "");
      break;
    default:
      break;
  }
}
