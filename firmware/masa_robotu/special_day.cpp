// Masa Robotu - Special days implementation
#include "special_day.h"
#include <EEPROM.h>
#include "sound.h"
#include "lcd_display.h"
#include "oled_face.h"
#include "romantic_mode.h"   // playAuraLee()

#define EE_SPECIAL_DAY_FIRST  4
// User decision (2026-11-28): a special day starts at 00:00. That night, rest
// is postponed until OK is pressed (implemented in stage 7).
#define SPECIAL_DAY_HOUR      0

// Dates and messages are in personal.h (private); personal_example.h holds placeholders.
#define PERSONAL_SPECIAL_DAYS
#include "personal_select.h"

// Happy Birthday - Hill sisters (public domain); the birthday melody
static const Note happyBirthday[] PROGMEM = {
  {784,300},{784,100},{880,400},{784,400},{1047,400},{988,800},
  {784,300},{784,100},{880,400},{784,400},{1175,400},{1047,800},
  {784,300},{784,100},{1568,400},{1319,400},{1047,400},{988,400},{880,800},
  {1397,300},{1397,100},{1319,400},{1047,400},{1175,400},{1047,1200},{0,800},
};

static int8_t activeDay = -1;

int8_t specialDayPending(uint8_t day, uint8_t month, uint8_t hour, uint16_t year) {
  if (hour < SPECIAL_DAY_HOUR) return -1;
  for (uint8_t i = 0; i < SPECIAL_DAY_COUNT; i++) {
    if (pgm_read_byte(&specialDayDates[i][0]) == day && pgm_read_byte(&specialDayDates[i][1]) == month) {
      uint8_t record = EEPROM.read(EE_SPECIAL_DAY_FIRST + i);
      if (record == (uint8_t)(year - 2000)) return -1;   // OK already pressed this year
      return i;
    }
  }
  return -1;
}

void specialDayStart(int8_t no) {
  if (no < 0 || no >= SPECIAL_DAY_COUNT) return;
  activeDay = no;
  lcdBacklight(true);
  lcdTypewriterStart(reinterpret_cast<const __FlashStringHelper*>(
      (const char*)pgm_read_ptr(&specialDayMessages[no])));
  if (no == 0) soundPlay(happyBirthday, sizeof(happyBirthday) / sizeof(happyBirthday[0]), true);
  else playAuraLee();
  faceHeartStart();
}

void specialDayStop() {
  if (activeDay < 0) return;
  activeDay = -1;
  soundStop();
  lcdTypewriterStop();
  faceHeartStop();
}

void specialDayComplete(uint16_t year) {
  if (activeDay < 0) return;
  // Written only once, at the moment of completion (saves EEPROM wear)
  EEPROM.update(EE_SPECIAL_DAY_FIRST + activeDay, (uint8_t)(year - 2000));
  specialDayStop();
}

void specialDayClearRecords() {
  for (uint8_t i = 0; i < SPECIAL_DAY_COUNT; i++) EEPROM.update(EE_SPECIAL_DAY_FIRST + i, 0xFF);
}
