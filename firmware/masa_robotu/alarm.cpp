// Masa Robotu - Daily alarm implementation
#include "alarm.h"
#include <EEPROM.h>
#include "sound.h"
#include "lcd_display.h"

#define EE_SIGNATURE 0
#define EE_HOUR      1
#define EE_MINUTE    2
#define EE_ON        3
#define SIGNATURE    0xA1

#define ALARM_RING_MS     120000UL   // stops by itself after 2 min
#define BLINK_MS          400

// Saved alarm (default: 07:00, off)
static uint8_t alarmHour = 7, alarmMinute = 0;
static bool alarmOn = false;

void alarmBegin() {
  if (EEPROM.read(EE_SIGNATURE) == SIGNATURE) {
    alarmHour = EEPROM.read(EE_HOUR) % 24;
    alarmMinute = EEPROM.read(EE_MINUTE) % 60;
    alarmOn = EEPROM.read(EE_ON) == 1;
  }
}

static void save() {
  // update(): skips the write if the value is unchanged (saves EEPROM wear)
  EEPROM.update(EE_HOUR, alarmHour);
  EEPROM.update(EE_MINUTE, alarmMinute);
  EEPROM.update(EE_ON, alarmOn ? 1 : 0);
  EEPROM.update(EE_SIGNATURE, SIGNATURE);
}

// =====================================================================
// Setup screen
// =====================================================================
static uint8_t editHour, editMinute;   // values being edited
static bool editOn;
static uint8_t field = 0;              // 0: hour, 1: minute, 2: state
static bool visible = true;            // blinking
static unsigned long lastBlink = 0;

static void twoDigits(char* p, uint8_t d) {
  p[0] = '0' + d / 10;
  p[1] = '0' + d % 10;
}

static void drawSetup() {
  char s[6];
  if (field == 0 && !visible) { s[0] = ' '; s[1] = ' '; } else twoDigits(s, editHour);
  s[2] = ':';
  if (field == 1 && !visible) { s[3] = ' '; s[4] = ' '; } else twoDigits(s + 3, editMinute);
  s[5] = '\0';
  lcdPrintRam(0, 9, s, 5);

  if (field == 2 && !visible) lcdPrintLine(1, F("Durum:"));
  else if (editOn) lcdPrintLine(1, F("Durum: Açık"));
  else lcdPrintLine(1, F("Durum: Kapalı"));
}

void alarmSetupStart() {
  editHour = alarmHour;
  editMinute = alarmMinute;
  editOn = alarmOn;
  field = 0;
  visible = true;
  lastBlink = millis();
  lcdBacklight(true);
  lcdPrintLine(0, F("Alarm:"));
  drawSetup();
}

bool alarmSetupKey(Key k) {
  switch (k) {
    case KEY_RIGHT: field = (field + 1) % 3; break;
    case KEY_LEFT: field = (field + 2) % 3; break;
    case KEY_UP:
    case KEY_DOWN: {
      bool increase = (k == KEY_UP);
      if (field == 0) editHour = increase ? (editHour + 1) % 24 : (editHour + 23) % 24;
      else if (field == 1) editMinute = increase ? (editMinute + 1) % 60 : (editMinute + 59) % 60;
      else editOn = !editOn;
      break;
    }
    case KEY_OK:
      alarmHour = editHour;
      alarmMinute = editMinute;
      alarmOn = editOn;
      save();
      return true;
    case KEY_HASH:
      return true;   // exit without saving (# exits every mode, 2026-11-28)
    default:
      return false;  // other keys are ignored
  }
  visible = true;    // show the value immediately after a change
  lastBlink = millis();
  drawSetup();
  return false;
}

void alarmSetupUpdate() {
  if (millis() - lastBlink >= BLINK_MS) {
    lastBlink = millis();
    visible = !visible;
    drawSetup();
  }
}

// =====================================================================
// Triggering and ringing
// =====================================================================
static bool rangThisMinute = false;

bool alarmIsDue(const RtcDateTime& t) {
  if (!alarmOn) return false;
  if (t.Hour() == alarmHour && t.Minute() == alarmMinute) {
    if (!rangThisMinute) {
      rangThisMinute = true;
      return true;
    }
  } else {
    rangThisMinute = false;
  }
  return false;
}

// Classic beep-beep: four short beeps and a pause (2000 Hz is the loudest tone)
static const Note alarmMelody[] PROGMEM = {
  {2000, 110}, {0, 70}, {2000, 110}, {0, 70},
  {2000, 110}, {0, 70}, {2000, 110}, {0, 600},
};

static bool ringing = false;
static unsigned long ringStart = 0;

void alarmRingStart() {
  lcdBacklight(true);
  lcdPrintLine(0, F("     ALARM"));
  char s[6];
  twoDigits(s, alarmHour);
  s[2] = ':';
  twoDigits(s + 3, alarmMinute);
  s[5] = '\0';
  lcdPrintLine(1, F(""));
  lcdPrintRam(1, 5, s, 5);
  soundPlay(alarmMelody, sizeof(alarmMelody) / sizeof(alarmMelody[0]), true);
  ringing = true;
  ringStart = millis();
}

void alarmSilence() {
  if (!ringing) return;
  ringing = false;
  soundStop();
}

bool alarmRingUpdate() {
  if (!ringing) return false;
  if (millis() - ringStart >= ALARM_RING_MS) {
    alarmSilence();
    return true;
  }
  return false;
}
