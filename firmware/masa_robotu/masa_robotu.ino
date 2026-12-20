// =====================================================================
// Masa Robotu - Arduino UNO desktop robot
// Main firmware. Project plan: PROJE_PLANI.md, decisions: master document (.md)
//
// Overview:
//  - Power-up: wake-up effect on the OLED + a short wake-up sound, "Normal Mod"
//    on the LCD (at least 2 s). Of the keys pressed during power-up only the
//    last one is applied, once power-up is over.
//  - Normal mode: the LCD switches between time/date and temperature/humidity
//    every 5 s, the DHT11 is read every 20 s. The pupils glide left and right.
//  - Sleep: after 1 min without a key. The LCD keeps updating, the DHT11 is read
//    every 120 s, the eyes close and peek briefly at 30/60/120/240/480... s.
//    Any key only wakes the robot (its function does not run).
//  - Remote keys start the modes (0 chat, 9 music, 7 alarm, 4 games ...).
// =====================================================================

// Serial Monitor debug messages: 1 = on (development), 0 = off (saves flash)
// 2026-11-28: turned OFF by user decision (the debug build did not fit, 102%).
// Setting it to 1 also enables the fake date/time commands, but then it does not fit.
#ifndef DEBUG_MODE
#define DEBUG_MODE 0
#endif
#if DEBUG_MODE
#define DBG_BEGIN() Serial.begin(9600)
#define DBG(x) Serial.print(x)
#define DBGLN(x) Serial.println(x)
#else
#define DBG_BEGIN()
#define DBG(x)
#define DBGLN(x)
#endif

#include "pins.h"
#include "sound.h"
#include "lcd_display.h"
#include "ir_remote.h"
#include "oled_face.h"
#include "sensors.h"
#include "music_mode.h"
#include "chat_mode.h"
#include "romantic_mode.h"
#include "alarm.h"
#include "special_day.h"
#include "night_rest.h"
#include "games.h"
#include "personal_select.h"   // secret code and day counter date

// --- Robot modes (master doc section 11) ---
enum RobotMode : uint8_t {
  MODE_NORMAL,
  MODE_CHAT,
  MODE_MUSIC,
  MODE_ROMANTIC,
  MODE_SURPRISE,       // removed on 2026-11-28 (unused)
  MODE_SPECIAL_DAY,
  MODE_SLEEP,
  MODE_NIGHT_REST,
  MODE_ALARM_SETUP,    // 7: alarm setup screen
  MODE_ALARM,          // alarm ringing
  MODE_PIANO,          // 8: piano
  MODE_STOPWATCH,      // 6: stopwatch
  MODE_GAMES           // 4: game menu and games (2026-12-19)
};

RobotMode mode = MODE_NORMAL;

// --- Settings (user decisions, 2026-11-27) ---
#define KEY_BEEP_HZ            2000
#define KEY_BEEP_MS            50
#define NORMAL_DHT_INTERVAL_MS 20000UL
#define SLEEP_DHT_INTERVAL_MS  120000UL
#define SLEEP_AFTER_MS         60000UL     // sleep after 1 min without a key
#define SLEEP_BACKLIGHT_OFF_MS 1800000UL   // asleep: LCD backlight off after 30 min without a key
#define SLEEP_OLED_OFF_MS      3600000UL   // asleep: OLED fully off after 1 hour without a key (2026-12-19)
#define PAGE_MS                5000UL      // time between the LCD info pages
#define NORMAL_TEXT_MS         2000UL      // "Normal Mod" stays at least this long
#define WAKE_SOUND_DELAY_MS    700UL       // sound once the eyes start to open
#define ALARM_SETUP_TIMEOUT_MS 30000UL     // alarm setup: exit after 30 s without a key

// --- Wake-up sound: a short rising 3-note jingle ---
const Note wakeUpSound[] PROGMEM = {
  {1047, 120},   // C6
  {1319, 120},   // E6
  {1568, 250},   // G6
};
#define WAKE_UP_NOTES (sizeof(wakeUpSound) / sizeof(wakeUpSound[0]))

// =====================================================================
// Normal info screen (LCD)
// =====================================================================
static const char dayNames[7][4] PROGMEM = {
  "Paz", "Pzt", "Sal", "Car", "Per", "Cum", "Cmt"   // RtcDateTime: 0 = Sunday
};

// Small formatting helpers (instead of snprintf/dtostrf; saves flash)
static char* twoDigits(char* p, uint8_t d) {
  *p++ = '0' + (d / 10) % 10;
  *p++ = '0' + d % 10;
  return p;
}

char* writeNumber(char* p, int value) {   // signed integer (also used by games.cpp)
  if (value < 0) { *p++ = '-'; value = -value; }
  char tmp[6];
  uint8_t n = 0;
  do { tmp[n++] = '0' + value % 10; value /= 10; } while (value > 0 && n < 6);
  while (n > 0) *p++ = tmp[--n];
  return p;
}

static uint8_t page = 0;
static unsigned long pageStart = 0;
static bool redrawScreen = true;
static uint8_t lastSecond = 255;
static uint8_t lastReading = 255;

void normalScreenStart() {
  page = 0;
  pageStart = millis();
  redrawScreen = true;
}

static void clockPage() {
  if (!clockIsValid()) {
    if (redrawScreen) {
      lcdPrintLine(0, F("Saat okunamadı"));
      lcdPrintLine(1, F(""));
      redrawScreen = false;
    }
    return;
  }
  const RtcDateTime& t = clockNow();
  if (!redrawScreen && t.Second() == lastSecond) return;

  char line[17];
  char* p = line;
  // "    14:35:08"
  for (uint8_t i = 0; i < 4; i++) *p++ = ' ';
  p = twoDigits(p, t.Hour()); *p++ = ':';
  p = twoDigits(p, t.Minute()); *p++ = ':';
  p = twoDigits(p, t.Second());
  *p = '\0';
  lcdPrintRam(0, 0, line, 16);

  // " 27.11.2026 Cum"
  p = line;
  *p++ = ' ';
  p = twoDigits(p, t.Day()); *p++ = '.';
  p = twoDigits(p, t.Month()); *p++ = '.';
  p = twoDigits(p, t.Year() / 100);
  p = twoDigits(p, t.Year() % 100);
  *p++ = ' ';
  strcpy_P(p, dayNames[t.DayOfWeek() % 7]);
  lcdPrintRam(1, 0, line, 16);

  lastSecond = t.Second();
  redrawScreen = false;
}

static void climatePage() {
  if (!redrawScreen && dhtReadingCount() == lastReading) return;
  lastReading = dhtReadingCount();
  redrawScreen = false;

  if (!dhtHasRead()) {
    lcdPrintLine(0, F("Ölçülüyor..."));   // "Measuring..."
    lcdPrintLine(1, F(""));
    return;
  }
  if (!dhtIsValid()) {
    lcdPrintLine(0, F("Sensör hatası!"));              // master doc 6.5
    lcdPrintLine(1, F(""));
    return;
  }

  char value[10];
  char* p = value;
  lcdPrintLine(0, F("Sıcaklık:"));                     // "Temperature:"
  int tenths = temperatureTenths();
  *p++ = ' ';
  if (tenths < 0) { *p++ = '-'; tenths = -tenths; }
  p = writeNumber(p, tenths / 10);                            // " 25.9"
  *p++ = '.';
  *p++ = '0' + tenths % 10;
  *p++ = (char)0xDF;                                          // degree sign
  *p++ = 'C';
  *p = '\0';
  lcdPrintRam(0, 9, value, 7);

  lcdPrintLine(1, F("Nem: %"));                        // "Humidity: %"
  p = writeNumber(value, humidity());                         // measured value
  *p = '\0';
  lcdPrintRam(1, 6, value, 10);
}

void normalScreenUpdate() {
  if (millis() - pageStart >= PAGE_MS) {
    page ^= 1;
    pageStart = millis();
    redrawScreen = true;
  }
  if (page == 0) clockPage();
  else climatePage();
}

// =====================================================================
// Power-up, sleep, keys
// =====================================================================
enum Startup : uint8_t { ST_WAKING, ST_DONE };
static Startup startup = ST_WAKING;
static unsigned long startupTime = 0;
static bool wakeSoundPlayed = false;
static Key pendingKey = KEY_NONE;
static unsigned long lastActivity = 0;

static void goToSleep() {
  mode = MODE_SLEEP;
  // User decision (2026-11-28): the LCD backlight does not turn off right away
  // while asleep; it turns off after 30 min without a key (in loop)
  dhtSetInterval(SLEEP_DHT_INTERVAL_MS);
  faceSleep();
  DBGLN(F("[mode] sleep"));
}

static void wakeFromSleep() {
  mode = MODE_NORMAL;
  lcdBacklight(true);
  dhtSetInterval(NORMAL_DHT_INTERVAL_MS);
  faceWakeFromSleep();
  DBGLN(F("[mode] normal (woke up)"));
}

// =====================================================================
// Hidden romantic mode entry: * and then the secret code within 5 s (user decision)
// While the code is typed the digits do not run their normal functions; a
// wrong code does nothing (the robot behaves normally).
// =====================================================================
// SECRET_CODE comes from personal.h (private) / personal_example.h
#define CODE_LENGTH      (sizeof(SECRET_CODE) - 1)
#define CODE_TIMEOUT_MS  5000UL

// The same code opens two hidden features (user decision 2026-11-28):
//   * + code -> romantic mode,   1 + code -> days-together counter
enum CodeTarget : uint8_t { TARGET_ROMANTIC, TARGET_DAY_COUNTER };
static CodeTarget codeTarget = TARGET_ROMANTIC;
static bool codeExpected = false;
static bool codeCorrect = true;
static uint8_t codeCount = 0;
static unsigned long codeStart = 0;

static char keyDigit(Key k) {
  if (k >= KEY_1 && k <= KEY_9) return (char)('1' + (k - KEY_1));
  if (k == KEY_0) return '0';
  return 0;
}

// =====================================================================
// Special days (stage 6): check, "Normal Mod" text after OK, test commands
// =====================================================================
#define SPECIAL_DAY_CHECK_MS  1000UL
static unsigned long lastSpecialDayCheck = 0;
static bool tempScreen = false;               // temporary screen (Normal Mod, day counter, Yazı/Tura)
static unsigned long tempScreenTime = 0;
static uint16_t tempScreenDuration = 2000;
static bool decisionPending = false;          // 3: the eyes think, then Yazı/Tura (heads/tails)
static uint8_t testDay = 0, testMonth = 0;    // 0: the real date is used
static bool testTimeSet = false;              // fake time for testing the night rest
static int32_t testOffsetSec = 0;

// The hour used for night rest decisions (may be a fake time when testing)
static uint8_t effectiveHour() {
  const RtcDateTime& s = clockNow();
  if (!testTimeSet) return s.Hour();
  int32_t g = (int32_t)s.Hour() * 3600L + s.Minute() * 60L + s.Second() + testOffsetSec;
  g %= 86400L;
  if (g < 0) g += 86400L;
  return (uint8_t)(g / 3600L);
}

// The temporary LCD text stays this long, then the normal info screen returns.
// A key press in normal mode closes it early.
static void tempScreenStart(uint16_t duration) {
  tempScreen = true;
  tempScreenTime = millis();
  tempScreenDuration = duration;
}

static void showNormalModeText() {
  lcdPrint(F("   Normal Mod"));
  tempScreenStart(NORMAL_TEXT_MS);
}

// 1 + code: days-together counter (TOGETHER_SINCE_* in personal.h = day 1), 10 s
#define DAY_COUNTER_MS 10000
static void showDayCounter() {
  if (!clockIsValid()) return;
  RtcDateTime firstDay(TOGETHER_SINCE_YEAR, TOGETHER_SINCE_MONTH, TOGETHER_SINCE_DAY, 0, 0, 0);
  int32_t n = (int32_t)clockNow().TotalDays() - (int32_t)firstDay.TotalDays() + 1;
  if (n < 1) n = 1;
  char digits[7];
  char* p = writeNumber(digits, (int)n);
  *p = '\0';
  uint8_t len = p - digits;
  uint8_t startCol = (16 - (len + 6)) / 2;     // " gün ❤" = 6 characters (user decision)
  lcdPrintLine(0, F("    Birlikte"));
  lcdPrintLine(1, F(""));
  lcdPrintRam(1, startCol, digits, len);
  lcdPrintLine(1, F(" gün ❤"), startCol + len);
  tempScreenStart(DAY_COUNTER_MS);
}

// 3: heads or tails (user decision 2026-12-20; was Evet / Hayır), result for 5 s
#define DECISION_MS 5000
static void decisionStart() {
  faceThink();
  lcdPrint(F("       ?"));
  tempScreenStart(60000);       // keep the normal screen away until the result
  decisionPending = true;
}

#ifndef TEST_COMMANDS
#define TEST_COMMANDS DEBUG_MODE   // fake date/time commands
#endif
#if TEST_COMMANDS
// Test commands (Serial Monitor, 9600, line ending "Newline"):
//   DATE ddmm    -> fake date for the special day check (e.g. DATE 0507)
//   DATE 0       -> back to the real date
//   CLEARDAYS    -> erase the special day "done" records
//   TIME hhmm    -> fake time for the night rest (e.g. TIME 2359), TIME - real time
// These commands disappear together with DEBUG_MODE 0.
static char commandBuffer[16];
static uint8_t commandLength = 0;

static void readTestCommand() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') {
      if (commandLength < sizeof(commandBuffer) - 1) commandBuffer[commandLength++] = c;
      continue;
    }
    if (commandLength == 0) continue;
    commandBuffer[commandLength] = '\0';
    commandLength = 0;
    if (strncmp_P(commandBuffer, PSTR("DATE "), 5) == 0) {
      const char* s = commandBuffer + 5;
      if (s[0] == '0' && s[1] == '\0') {
        testDay = testMonth = 0;
        DBGLN(F("[test] real date"));
      } else if (strlen(s) == 4) {
        testDay = (s[0] - '0') * 10 + (s[1] - '0');
        testMonth = (s[2] - '0') * 10 + (s[3] - '0');
        DBG(F("[test] fake date day/month: "));
        DBG(testDay); DBG('/'); DBGLN(testMonth);
      }
    } else if (strncmp_P(commandBuffer, PSTR("TIME "), 5) == 0) {
      // TIME hhmm -> fake time for the night rest (time keeps running)
      // TIME -    -> back to the real time
      const char* s = commandBuffer + 5;
      if (s[0] == '-') {
        testTimeSet = false;
        DBGLN(F("[test] real time"));
      } else if (strlen(s) == 4) {
        int32_t target = ((s[0] - '0') * 10L + (s[1] - '0')) * 3600L +
                         ((s[2] - '0') * 10L + (s[3] - '0')) * 60L;
        const RtcDateTime& t = clockNow();
        testOffsetSec = target - ((int32_t)t.Hour() * 3600L + t.Minute() * 60L + t.Second());
        testTimeSet = true;
        DBG(F("[test] fake time: "));
        DBGLN(s);
      }
    } else if (strcmp_P(commandBuffer, PSTR("CLEARDAYS")) == 0) {
      specialDayClearRecords();
      DBGLN(F("[test] special day records erased"));
    }
  }
}
#endif

// =====================================================================
// 8: Piano, 6: Stopwatch (user choice 2026-11-28)
// =====================================================================
#define MODE_TIMEOUT_MS 60000UL   // piano / stopped stopwatch: exit after 1 min without a key

// 1-8: C6 .. C7 (the buzzer sounds good in this range)
static const uint16_t pianoNotes[8] PROGMEM = {1047, 1175, 1319, 1397, 1568, 1760, 1976, 2093};
static const char pn0[] PROGMEM = "Do";
static const char pn1[] PROGMEM = "Re";
static const char pn2[] PROGMEM = "Mi";
static const char pn3[] PROGMEM = "Fa";
static const char pn4[] PROGMEM = "Sol";
static const char pn5[] PROGMEM = "La";
static const char pn6[] PROGMEM = "Si";
static const char pn7[] PROGMEM = "Do";
static const char* const noteNames[8] PROGMEM = {pn0, pn1, pn2, pn3, pn4, pn5, pn6, pn7};

static void pianoStart() {
  mode = MODE_PIANO;
  irSetRepeatGuard(150);        // so it can be played quickly
  faceDanceStart();
  lcdPrintLine(0, F("  Piyano Modu"));
  lcdPrintLine(1, F(""));
}

static void pianoStop() {
  irSetRepeatGuard(500);
  faceDanceStop();
  mode = MODE_NORMAL;
  normalScreenStart();
}

static bool swRunning = false;
static unsigned long swStart = 0, swAccumulated = 0, swLastShown = 0;

static void stopwatchShow() {
  unsigned long ms = swAccumulated + (swRunning ? millis() - swStart : 0);
  unsigned long sec = ms / 1000;
  char s[8];
  char* p = twoDigits(s, (sec / 60) % 100);
  *p++ = ':';
  p = twoDigits(p, sec % 60);
  *p++ = '.';
  *p++ = '0' + (ms / 100) % 10;
  *p = '\0';
  lcdPrintRam(1, 4, s, 7);         // "05:12.3"
}

static void stopwatchStart() {
  mode = MODE_STOPWATCH;
  swRunning = false;
  swAccumulated = 0;
  lcdPrintLine(0, F("   Kronometre"));
  lcdPrintLine(1, F(""));
  stopwatchShow();
}

static void handleKey(Key k) {
  if (!codeExpected) {          // code digits are never written to the serial port
    DBG(F("[key] "));
    DBGLN(keyName(k));
  }
  lastActivity = millis();

  // User decision (2026-11-28): # exits every mode.

  // Special day: OK or # is accepted (saves, stops the melody)
  if (mode == MODE_SPECIAL_DAY) {
    if (k != KEY_OK && k != KEY_HASH) return;
    soundBeep(KEY_BEEP_HZ, KEY_BEEP_MS);
    specialDayComplete(clockNow().Year());
    mode = MODE_NORMAL;
    showNormalModeText();
    DBGLN(F("[mode] normal (special day done)"));
    return;
  }

  // Piano: 1-8 notes, # exits; other keys are ignored
  if (mode == MODE_PIANO) {
    if (k == KEY_HASH) {
      soundBeep(KEY_BEEP_HZ, KEY_BEEP_MS);
      pianoStop();
    } else if (k >= KEY_1 && k <= KEY_8) {
      uint8_t i = k - KEY_1;
      soundBeep(pgm_read_word(&pianoNotes[i]), 300);
      faceDanceBeat();
      lcdPrintLine(1, F(""));
      lcdPrintLine(1, reinterpret_cast<const __FlashStringHelper*>(
                          (const char*)pgm_read_ptr(&noteNames[i])), 7);
    }
    return;
  }

  // Stopwatch: OK start/stop, Down reset, # exit
  if (mode == MODE_STOPWATCH) {
    if (k != KEY_OK && k != KEY_DOWN && k != KEY_HASH) return;
    soundBeep(KEY_BEEP_HZ, KEY_BEEP_MS);
    if (k == KEY_HASH) {
      mode = MODE_NORMAL;
      normalScreenStart();
      return;
    }
    if (k == KEY_OK) {
      if (swRunning) swAccumulated += millis() - swStart;
      else swStart = millis();
      swRunning = !swRunning;
    } else {
      swRunning = false;
      swAccumulated = 0;
    }
    stopwatchShow();
    return;
  }

  // Alarm ringing: any key silences it
  if (mode == MODE_ALARM) {
    alarmSilence();
    mode = MODE_NORMAL;
    normalScreenStart();
    DBGLN(F("[mode] normal (alarm silenced)"));
    return;
  }

  // Alarm setup: Right/Left field, Up/Down value, OK save, # cancel
  if (mode == MODE_ALARM_SETUP) {
    soundBeep(KEY_BEEP_HZ, KEY_BEEP_MS);
    if (alarmSetupKey(k)) {
      mode = MODE_NORMAL;
      normalScreenStart();
      DBGLN(F("[mode] normal (left alarm setup)"));
    }
    return;
  }

  // Romantic mode: OK new message (no beep, the melody keeps playing), # exit;
  // other keys are silently ignored
  if (mode == MODE_ROMANTIC) {
    if (k == KEY_OK) {
      romanticNextMessage();
      return;
    }
    if (k != KEY_HASH) return;
    soundBeep(KEY_BEEP_HZ, KEY_BEEP_MS);
    romanticStop();
    mode = MODE_NORMAL;
    normalScreenStart();
    DBGLN(F("[mode] normal (left romantic)"));
    return;
  }

  // Games: OK, # and the arrow keys; other keys are silently ignored
  if (mode == MODE_GAMES) {
    if (k != KEY_OK && k != KEY_HASH && (k < KEY_UP || k > KEY_DOWN)) return;
    soundBeep(KEY_BEEP_HZ, KEY_BEEP_MS);
    if (gamesKey(k)) {
      mode = MODE_NORMAL;
      normalScreenStart();
    }
    return;
  }

  // Music mode: Right/Left song, # exit; other keys are silently ignored
  if (mode == MODE_MUSIC) {
    if (k != KEY_HASH && k != KEY_RIGHT && k != KEY_LEFT) return;
    soundBeep(KEY_BEEP_HZ, KEY_BEEP_MS);
    if (k == KEY_HASH) {
      musicStop();
      mode = MODE_NORMAL;
      normalScreenStart();
      DBGLN(F("[mode] normal (left music)"));
    } else {
      musicKey(k);
    }
    return;
  }

  // Chat mode: # closes the mode; other keys are silently ignored
  if (mode == MODE_CHAT) {
    if (k != KEY_HASH) return;
    soundBeep(KEY_BEEP_HZ, KEY_BEEP_MS);
    chatStop();
    mode = MODE_NORMAL;
    normalScreenStart();
    DBGLN(F("[mode] normal (left chat)"));
    return;
  }

  soundBeep(KEY_BEEP_HZ, KEY_BEEP_MS);

  if (mode == MODE_SLEEP) {
    wakeFromSleep();   // user decision: a key only wakes the robot
    return;
  }

  // MODE_NORMAL
  if (codeExpected) {
    if (millis() - codeStart <= CODE_TIMEOUT_MS) {
      char d = keyDigit(k);
      if (d) {
        if (d != SECRET_CODE[codeCount]) codeCorrect = false;
        codeCount++;
        if (codeCount >= CODE_LENGTH) {
          codeExpected = false;
          if (codeCorrect && codeTarget == TARGET_ROMANTIC) {
            mode = MODE_ROMANTIC;
            romanticStart();
            DBGLN(F("[mode] romantic"));
          } else if (codeCorrect) {
            showDayCounter();
            DBGLN(F("[hidden] day counter"));
          }
        }
        return;   // code digit: its normal function does not run
      }
    }
    codeExpected = false;   // timed out or not a digit: handled normally
  }

  // A key while a temporary screen is shown (day counter, Yazı/Tura, Normal Mod): close it early
  if (tempScreen) {
    tempScreen = false;
    decisionPending = false;
    normalScreenStart();
  }

  switch (k) {
    case KEY_STAR:             // hidden: * + code -> romantic mode
    case KEY_1:                // hidden: 1 + code -> day counter
      codeTarget = (k == KEY_STAR) ? TARGET_ROMANTIC : TARGET_DAY_COUNTER;
      codeExpected = true;
      codeCorrect = true;
      codeCount = 0;
      codeStart = millis();
      break;
    // User decision (2026-12-19): the wink moved from 2 to OK, the robot speech
    // on 4 was removed; with the arrow keys the eyes look that way (3 s).
    case KEY_OK:
      faceWink();
      break;
    case KEY_UP:    faceLook(0, -1); break;
    case KEY_DOWN:  faceLook(0, 1);  break;
    case KEY_LEFT:  faceLook(-1, 0); break;
    case KEY_RIGHT: faceLook(1, 0);  break;
    case KEY_4:                // game menu (2026-12-19)
      mode = MODE_GAMES;
      gamesStart();
      break;
    case KEY_6:                // stopwatch
      stopwatchStart();
      break;
    case KEY_8:                // piano
      pianoStart();
      break;
    case KEY_3:
      decisionStart();
      break;
    case KEY_9:
      mode = MODE_MUSIC;
      musicStart();
      DBGLN(F("[mode] music"));
      break;
    case KEY_0:
      mode = MODE_CHAT;
      chatStart();
      DBGLN(F("[mode] chat"));
      break;
    case KEY_7:
      mode = MODE_ALARM_SETUP;
      alarmSetupStart();
      DBGLN(F("[mode] alarm setup"));
      break;
    default:
      // Keys 2 and 5 have no function at the moment
      break;
  }
}

// Power-up (and the 08:00 wake-up): wake-up effect + sound, "Normal Mod" on the LCD
static void startupBegin() {
  dhtSetInterval(NORMAL_DHT_INTERVAL_MS);
  lcdPrint(F("   Normal Mod"));
  faceWakeUp();
  startup = ST_WAKING;
  wakeSoundPlayed = false;
  pendingKey = KEY_NONE;
  mode = MODE_NORMAL;
  startupTime = millis();
}

void setup() {
  DBG_BEGIN();
  DBGLN(F("Masa Robotu"));

  soundBegin();
  if (!lcdBegin()) DBGLN(F("ERROR: LCD not found"));
  irBegin();
  sensorsBegin();
  alarmBegin();
  faceBegin();
  DBG(F("OLED frame time (ms): "));
  DBGLN(faceLastDrawMs());

  dhtSetInterval(NORMAL_DHT_INTERVAL_MS);

  // If power comes back at night (00:00-08:00) and no special day is pending,
  // go straight to rest (master doc 9: "if it comes at 03:00 the rest continues")
  const RtcDateTime& s = clockNow();
  if (clockIsValid() && s.Hour() < NIGHT_END_HOUR &&
      specialDayPending(s.Day(), s.Month(), s.Hour(), s.Year()) < 0) {
    startup = ST_DONE;
    mode = MODE_NIGHT_REST;
    nightRestEnter();
    DBGLN(F("[mode] night rest (at power-up)"));
    return;
  }
  startupBegin();
}

void loop() {
  // --- Night rest: 8 s power-saving sleep, then check the clock ---
  if (mode == MODE_NIGHT_REST) {
#if DEBUG_MODE
    Serial.flush();
#endif
    nightRestSleep();
    clockReadNow();
    (void)irRead();                      // keys pressed at night are ignored
    if (!clockIsValid()) {               // don't get stuck if the clock cannot be read
      nightRestExit();
      startupBegin();
      return;
    }
    if (alarmIsDue(clockNow())) {        // alarm: wake up and ring; rest resumes once silenced
      nightRestExit();
      faceWakeFromSleep();
      mode = MODE_ALARM;
      alarmRingStart();
      DBGLN(F("[mode] ALARM (night)"));
      return;
    }
    if (effectiveHour() >= NIGHT_END_HOUR) {   // 08:00: wake up with sound, like at power-up
      nightRestExit();
      startupBegin();
      DBGLN(F("[mode] night rest over"));
    }
    return;
  }

  soundUpdate();
  musicUpdate();     // right after soundUpdate: the dance frame is drawn at the note start
  lcdUpdate();
  sensorsUpdate();
  faceUpdate();

  Key k = irRead();
  Key held = irHeldKey();   // held key (only used in the alarm setup)

  if (startup == ST_WAKING) {
    if (!wakeSoundPlayed && millis() - startupTime >= WAKE_SOUND_DELAY_MS) {
      soundPlay(wakeUpSound, WAKE_UP_NOTES, false);
      wakeSoundPlayed = true;
    }
    if (k != KEY_NONE) pendingKey = k;   // only the last key is kept
    if (!faceIsBusy() && millis() - startupTime >= NORMAL_TEXT_MS) {
      startup = ST_DONE;
      mode = MODE_NORMAL;
      normalScreenStart();
      lastActivity = millis();
      DBGLN(F("[mode] normal"));
      if (pendingKey != KEY_NONE) {
        handleKey(pendingKey);
        pendingKey = KEY_NONE;
      }
    }
    return;
  }

  if (k != KEY_NONE) handleKey(k);

  // --- Alarm ---
  if (mode == MODE_ALARM_SETUP) {
    // Holding Up/Down steps the value quickly (no beep)
    if (held == KEY_UP || held == KEY_DOWN) {
      alarmSetupKey(held);
      lastActivity = millis();
    }
    alarmSetupUpdate();
    if (millis() - lastActivity >= ALARM_SETUP_TIMEOUT_MS) {   // exit without saving
      mode = MODE_NORMAL;
      normalScreenStart();
    }
  }
  if (mode == MODE_ALARM && alarmRingUpdate()) {   // 2 min are over, it stopped by itself
    mode = MODE_NORMAL;
    normalScreenStart();
    lastActivity = millis();
  }
  if (mode != MODE_ALARM && mode != MODE_ALARM_SETUP && clockIsValid() &&
      alarmIsDue(clockNow())) {
    // Stop the running mode, wake up if asleep, start the alarm
    if (mode == MODE_MUSIC) musicStop();
    else if (mode == MODE_CHAT) chatStop();
    else if (mode == MODE_ROMANTIC) romanticStop();
    else if (mode == MODE_SPECIAL_DAY) specialDayStop();   // not saved, starts again after the alarm
    else if (mode == MODE_PIANO) { irSetRepeatGuard(500); faceDanceStop(); }
    else if (mode == MODE_GAMES) gamesStop();
    else if (mode == MODE_SLEEP) {
      dhtSetInterval(NORMAL_DHT_INTERVAL_MS);
      faceWakeFromSleep();
    }
    codeExpected = false;
    mode = MODE_ALARM;
    alarmRingStart();
    DBGLN(F("[mode] ALARM"));
  }

  // --- Stopwatch / piano / games (5 / Morse was removed by user decision on 2026-12-20) ---
  if (mode == MODE_STOPWATCH) {
    if (swRunning && millis() - swLastShown >= 100) {
      swLastShown = millis();
      stopwatchShow();
    }
    if (!swRunning && millis() - lastActivity >= MODE_TIMEOUT_MS) {
      mode = MODE_NORMAL;
      normalScreenStart();
    }
  }
  if (mode == MODE_PIANO && millis() - lastActivity >= MODE_TIMEOUT_MS) pianoStop();
  if (mode == MODE_GAMES) {
    gamesUpdate();
    if (millis() - lastActivity >= MODE_TIMEOUT_MS) {   // exit after 1 min without a key
      gamesStop();
      mode = MODE_NORMAL;
      normalScreenStart();
    }
  }

  if (mode == MODE_CHAT && chatUpdate()) {
    // The message was typed and stayed on screen for 10 s: back to normal mode
    mode = MODE_NORMAL;
    normalScreenStart();
    lastActivity = millis();
    DBGLN(F("[mode] normal (chat over)"));
  }

#if TEST_COMMANDS
  readTestCommand();
#endif

  // --- Special day check (once a second; in normal mode or asleep) ---
  if ((mode == MODE_NORMAL || mode == MODE_SLEEP) && clockIsValid() &&
      millis() - lastSpecialDayCheck >= SPECIAL_DAY_CHECK_MS) {
    lastSpecialDayCheck = millis();
    const RtcDateTime& s = clockNow();
    uint8_t day = testDay ? testDay : s.Day();
    uint8_t month = testDay ? testMonth : s.Month();
    int8_t no = specialDayPending(day, month, s.Hour(), s.Year());
    if (no >= 0) {
      if (mode == MODE_SLEEP) dhtSetInterval(NORMAL_DHT_INTERVAL_MS);
      codeExpected = false;
      tempScreen = false;
      mode = MODE_SPECIAL_DAY;
      specialDayStart(no);
      DBG(F("[mode] special day "));
      DBGLN(no);
    } else if (effectiveHour() < NIGHT_END_HOUR && !tempScreen) {
      // 00:00-08:00: night rest (if a special day is pending, it starts above instead)
      codeExpected = false;
      mode = MODE_NIGHT_REST;
      nightRestEnter();
      DBGLN(F("[mode] night rest"));
    }
  }

  // 3: once the eyes finish thinking, show the result
  if (decisionPending && !faceIsBusy()) {
    decisionPending = false;
    if (random(2)) lcdPrint(F("      Yazı"));
    else lcdPrint(F("      Tura"));
    tempScreenStart(DECISION_MS);
  }

  // The temporary text (e.g. "Normal Mod" after OK) disappears after its time
  if (tempScreen && millis() - tempScreenTime >= tempScreenDuration) {
    tempScreen = false;
    normalScreenStart();
  }

  if ((mode == MODE_NORMAL || mode == MODE_SLEEP) && !tempScreen) normalScreenUpdate();

  if (mode == MODE_NORMAL && millis() - lastActivity >= SLEEP_AFTER_MS) goToSleep();

  // Asleep: the LCD backlight turns off after 30 min without a key (once)
  static bool sleepBacklightOff = false;
  if (mode != MODE_SLEEP) sleepBacklightOff = false;
  else if (!sleepBacklightOff && millis() - lastActivity >= SLEEP_BACKLIGHT_OFF_MS) {
    lcdBacklight(false);
    sleepBacklightOff = true;
  }

  // User decision (2026-12-19): asleep, the OLED turns fully off after 1 hour
  // without a key (the eyes disappear and the peeks stop; no power is wasted).
  // When the robot leaves sleep for any reason (key, alarm, special day) the
  // OLED turns back on. The night rest manages the OLED by itself.
  static bool sleepOledOff = false;
  if (mode == MODE_SLEEP) {
    if (!sleepOledOff && millis() - lastActivity >= SLEEP_OLED_OFF_MS) {
      facePower(false);
      sleepOledOff = true;
    }
  } else if (sleepOledOff && mode != MODE_NIGHT_REST) {
    facePower(true);
    sleepOledOff = false;
  }
}
