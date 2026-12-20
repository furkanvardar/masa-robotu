// Masa Robotu - 16x2 LCD manager implementation (LiquidCrystal_I2C, address 0x27)
#include "lcd_display.h"
#include <Wire.h>
// User decision (2026-11-28): LiquidCrystal_I2C is used to save flash (~2.7 KB).
// If it causes trouble, delete this line to go back to hd44780.
#define LCD_LCI2C
#ifdef LCD_LCI2C
#include <LiquidCrystal_I2C.h>
#define LCD_ADDRESS 0x27   // address found in test 1.3
static LiquidCrystal_I2C lcd(LCD_ADDRESS, 16, 2);
#else
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>
static hd44780_I2Cexp lcd;
#endif

#define LCD_COLS 16
#define LCD_ROWS 2
#define TYPEWRITER_CHAR_MS   100
#define TYPEWRITER_SCREEN_MS 1000

// Custom character slots (LCD CGRAM 0-7)
enum {
  CC_C_CEDILLA = 0,  // ç
  CC_G_BREVE,        // ğ
  CC_DOTLESS_I,      // ı
  CC_O_UMLAUT,       // ö
  CC_S_CEDILLA,      // ş
  CC_U_UMLAUT,       // ü
  CC_CAPITAL_I_DOT,  // İ
  CC_HEART           // ❤
};

static const uint8_t customChars[8][8] PROGMEM = {
  {0x00, 0x00, 0x0E, 0x10, 0x10, 0x11, 0x0E, 0x04},  // ç
  {0x0E, 0x00, 0x0F, 0x11, 0x11, 0x0F, 0x01, 0x0E},  // ğ
  {0x00, 0x00, 0x0C, 0x04, 0x04, 0x04, 0x0E, 0x00},  // ı
  {0x0A, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E, 0x00},  // ö
  {0x00, 0x00, 0x0E, 0x10, 0x0E, 0x01, 0x1E, 0x04},  // ş
  {0x0A, 0x00, 0x11, 0x11, 0x11, 0x13, 0x0D, 0x00},  // ü
  {0x04, 0x00, 0x0E, 0x04, 0x04, 0x04, 0x0E, 0x00},  // İ
  {0x00, 0x0A, 0x1F, 0x1F, 0x1F, 0x0E, 0x04, 0x00},  // ❤
};

// Special return values
#define CH_END      -1
#define CH_NEWLINE  -2   // '\n'
#define CH_SCREEN   -3   // '|'

// Decodes the next display character from a UTF-8 string in flash.
// Returns an LCD character code 0-255 or one of the CH_* values.
static int nextChar(const char*& p) {
  uint8_t b = pgm_read_byte(p);
  if (b == 0) return CH_END;
  p++;
  if (b == '\n') return CH_NEWLINE;
  if (b == '|') return CH_SCREEN;
  if (b < 0x80) return b;

  uint8_t b2 = pgm_read_byte(p);
  if (b2 == 0) return '?';
  p++;
  if (b == 0xC3) {
    switch (b2) {
      case 0xA7: return CC_C_CEDILLA;  // ç
      case 0x87: return 'C';           // Ç
      case 0xB6: return CC_O_UMLAUT;   // ö
      case 0x96: return 'O';           // Ö
      case 0xBC: return CC_U_UMLAUT;   // ü
      case 0x9C: return 'U';           // Ü
      case 0xA2: return 'a';           // â (not on the LCD)
      case 0x82: return 'A';           // Â
      case 0xAE: return 'i';           // î
      case 0xBB: return 'u';           // û
    }
    return '?';
  }
  if (b == 0xC4) {
    switch (b2) {
      case 0x9F: return CC_G_BREVE;       // ğ
      case 0x9E: return 'G';              // Ğ
      case 0xB1: return CC_DOTLESS_I;     // ı
      case 0xB0: return CC_CAPITAL_I_DOT; // İ
    }
    return '?';
  }
  if (b == 0xC5) {
    switch (b2) {
      case 0x9F: return CC_S_CEDILLA;  // ş
      case 0x9E: return 'S';           // Ş
    }
    return '?';
  }
  if (b == 0xE2) {
    uint8_t b3 = pgm_read_byte(p);
    if (b3 == 0) return '?';
    p++;
    if (b2 == 0x9D && b3 == 0xA4) {
      // ❤ and an optional variation selector after it (EF B8 8F) are skipped
      if (pgm_read_byte(p) == 0xEF && pgm_read_byte(p + 1) == 0xB8 &&
          pgm_read_byte(p + 2) == 0x8F) {
        p += 3;
      }
      return CC_HEART;
    }
    return '?';
  }
  // Other unsupported multi-byte characters: skip the continuation bytes
  while ((pgm_read_byte(p) & 0xC0) == 0x80) p++;
  return '?';
}

// --- Cursor tracking ---
static uint8_t col = 0, row = 0;

static void clearScreen() {
  lcd.clear();
  col = 0;
  row = 0;
}

// Writes one character at the cursor; wraps to the second row when a row is full.
static void putChar(int c) {
  if (c == CH_NEWLINE) {
    if (row < LCD_ROWS - 1) {
      row++;
      col = 0;
      lcd.setCursor(col, row);
    }
    return;
  }
  if (col >= LCD_COLS) {
    if (row >= LCD_ROWS - 1) return;  // screen full, the rest is dropped
    row++;
    col = 0;
    lcd.setCursor(col, row);
  }
  lcd.write((uint8_t)c);
  col++;
}

// --- Typewriter state ---
enum TypewriterState { TW_IDLE, TW_TYPING, TW_SCREEN_WAIT, TW_DONE };
static TypewriterState twState = TW_IDLE;
static const char* twPos = nullptr;
static unsigned long twLastTime = 0;

bool lcdBegin() {
#ifdef LCD_LCI2C
  Wire.begin();
  Wire.beginTransmission(LCD_ADDRESS);
  if (Wire.endTransmission() != 0) return false;   // the LCD does not answer
  lcd.init();
#else
  if (lcd.begin(LCD_COLS, LCD_ROWS) != 0) return false;
#endif
  uint8_t pattern[8];
  for (uint8_t i = 0; i < 8; i++) {
    memcpy_P(pattern, customChars[i], 8);
    lcd.createChar(i, pattern);
  }
  lcd.backlight();
  clearScreen();
  return true;
}

void lcdPrint(const __FlashStringHelper* text) {
  twState = TW_IDLE;
  clearScreen();
  const char* p = reinterpret_cast<const char*>(text);
  int c;
  while ((c = nextChar(p)) != CH_END) {
    if (c == CH_SCREEN) c = CH_NEWLINE;  // when printing at once, '|' acts like a newline
    putChar(c);
  }
}

void lcdPrintLine(uint8_t rowNo, const __FlashStringHelper* text, uint8_t startCol) {
  if (rowNo >= LCD_ROWS) return;
  twState = TW_IDLE;
  if (startCol == 0) {
    lcd.setCursor(0, rowNo);
    for (uint8_t i = 0; i < LCD_COLS; i++) lcd.write(' ');
  }
  row = rowNo;
  col = startCol;
  lcd.setCursor(col, row);
  const char* p = reinterpret_cast<const char*>(text);
  int c;
  while ((c = nextChar(p)) != CH_END) {
    if (c == CH_NEWLINE || c == CH_SCREEN) break;  // single row only
    if (col >= LCD_COLS) break;
    lcd.write((uint8_t)c);
    col++;
  }
}

void lcdPrintRam(uint8_t rowNo, uint8_t startCol, const char* text, uint8_t width) {
  if (rowNo >= LCD_ROWS || startCol >= LCD_COLS) return;
  if (startCol + width > LCD_COLS) width = LCD_COLS - startCol;
  lcd.setCursor(startCol, rowNo);
  uint8_t i = 0;
  for (; i < width && text[i] != '\0'; i++) lcd.write((uint8_t)text[i]);
  for (; i < width; i++) lcd.write(' ');
  row = rowNo;
  col = startCol + width;
}

void lcdTypewriterStart(const __FlashStringHelper* text) {
  clearScreen();
  twPos = reinterpret_cast<const char*>(text);
  twState = TW_TYPING;
  twLastTime = millis() - TYPEWRITER_CHAR_MS;  // first character right away
}

bool lcdTypewriterDone() {
  return twState == TW_DONE || twState == TW_IDLE;
}

void lcdTypewriterStop() {
  twState = TW_IDLE;
}

void lcdDisplay(bool on) {
  if (on) lcd.display();
  else lcd.noDisplay();
}

void lcdBacklight(bool on) {
  if (on) lcd.backlight();
  else lcd.noBacklight();
}

void lcdUpdate() {
  unsigned long now = millis();

  if (twState == TW_SCREEN_WAIT) {
    if (now - twLastTime >= TYPEWRITER_SCREEN_MS) {
      clearScreen();
      twState = TW_TYPING;
      twLastTime = now - TYPEWRITER_CHAR_MS;
    }
    return;
  }

  if (twState != TW_TYPING) return;
  if (now - twLastTime < TYPEWRITER_CHAR_MS) return;

  int c = nextChar(twPos);
  // A newline does not use up a character slot
  while (c == CH_NEWLINE) {
    putChar(c);
    c = nextChar(twPos);
  }

  if (c == CH_END) {
    twState = TW_DONE;
  } else if (c == CH_SCREEN) {
    twState = TW_SCREEN_WAIT;
    twLastTime = now;
  } else {
    putChar(c);
    twLastTime = now;
  }
}
