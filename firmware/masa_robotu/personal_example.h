// Masa Robotu - example personal content
// The real personal.h (private messages, dates and the secret code) is not part
// of the public repository. personal_select.h falls back to this file, so the
// firmware still builds. To customize: copy this file to personal.h and edit it.
// LCD texts: '\n' second row, '|' new screen (1 s pause), max 16 characters per row.
#pragma once

// --- Hidden features (masa_robotu.ino) ---
// * + code -> romantic mode,  1 + code -> days-together counter
#define SECRET_CODE "1234"
// Days-together counter: this date is day 1
#define TOGETHER_SINCE_YEAR  2026
#define TOGETHER_SINCE_MONTH 1
#define TOGETHER_SINCE_DAY   1

// --- Romantic mode messages (romantic_mode.cpp) ---
#ifdef PERSONAL_ROMANTIC_MESSAGES
static const char r1[] PROGMEM = "Example message\n#1";
static const char r2[] PROGMEM = "Example message\n#2|Second screen\nof message #2";
static const char r3[] PROGMEM = "Example message\n#3";

static const char* const romanticMessages[] PROGMEM = { r1, r2, r3 };
#endif

// --- Special days (special_day.cpp) ---
// Starts at 00:00 on the date and stays until OK. Entry 0 plays Happy Birthday,
// the others Aura Lee. One EEPROM byte per entry from address 4 (max 8 entries).
#ifdef PERSONAL_SPECIAL_DAYS
#define SPECIAL_DAY_COUNT 2
static const uint8_t specialDayDates[SPECIAL_DAY_COUNT][2] PROGMEM = {   // day, month
  {1, 6},
  {1, 9},
};
static const char sd0[] PROGMEM = "Example\nbirthday";
static const char sd1[] PROGMEM = "Example\nspecial day";
static const char* const specialDayMessages[SPECIAL_DAY_COUNT] PROGMEM = { sd0, sd1 };
#endif
