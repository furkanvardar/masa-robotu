// Masa Robotu - Chat mode implementation
#include "chat_mode.h"
#include "lcd_display.h"
#include "oled_face.h"

#define CHAT_HOLD_MS 10000UL   // how long the message stays after typing ends

// The messages are the texts the user gave on 2026-11-28 (never changed).
// Split to fit the 16x2 LCD: '\n' second row, '|' new screen (1 s pause).
// Capital Ş/Ö/Ü/Ç/Ğ show as S O U C G on the LCD, 'â' shows as a.

// --- 1. Engineering and software jokes ---
static const char m1[] PROGMEM = "Hayatımda syntax\nerror var,|mutluluğu\nbulamıyorum.";
static const char m2[] PROGMEM = "Seni görünce\nişlemci|kullanımım\n%100 oldu.";
static const char m3[] PROGMEM = "Benim sevgim\nrecursive,|sonu gelmiyor.";
static const char m4[] PROGMEM = "Wi-Fi çekmiyor\nama ilgi|beklentim full\nçekiyor.";
static const char m5[] PROGMEM = "Anakartım\nsağlam,|karakterim\nbiraz bozuk.";
static const char m6[] PROGMEM = "Seni aramak için\nBinary Search|yaptım, yine\nbulamadım.";

// --- 2. Funny messages ---
static const char m7[] PROGMEM = "Bugün çok önemli\nbir karar aldım:|Hiçbir şey\nyapmayacağım.";
static const char m8[] PROGMEM = "Şu an\ndüşünüyormuş|gibi yapıyorum.";
static const char m9[] PROGMEM = "Biraz sessizlik\nlütfen,|işlemcim hayal\nkuruyor.";
static const char m10[] PROGMEM = "Ben robotum\nama dedikoduyu|severim.";
static const char m11[] PROGMEM = "Bugün kendimi\ngüncelledim,|hâlâ aynı ben!";
static const char m12[] PROGMEM = "Bana bakmayı\nbırak,|utanıyorum!";
static const char m13[] PROGMEM = "Uyarı:\nAşırı sevimlilik|algılandı.";

static const char* const messages[] PROGMEM = {
  m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13,
};
#define MESSAGE_COUNT (sizeof(messages) / sizeof(messages[0]))

static bool active = false;
static bool holding = false;
static unsigned long holdStart = 0;
static int8_t lastMessage = -1;

void chatStart() {
  uint8_t i;
  do {
    i = random(MESSAGE_COUNT);
  } while (MESSAGE_COUNT > 1 && (int8_t)i == lastMessage);   // never the same twice in a row
  lastMessage = i;

  const char* text = (const char*)pgm_read_ptr(&messages[i]);
  lcdTypewriterStart(reinterpret_cast<const __FlashStringHelper*>(text));
  faceReadingStart();
  active = true;
  holding = false;
}

void chatStop() {
  if (!active) return;
  active = false;
  lcdTypewriterStop();
  faceReadingStop();
}

bool chatUpdate() {
  if (!active) return false;
  if (!holding) {
    if (lcdTypewriterDone()) {
      holding = true;
      holdStart = millis();
    }
    return false;
  }
  if (millis() - holdStart >= CHAT_HOLD_MS) {
    chatStop();
    return true;
  }
  return false;
}
