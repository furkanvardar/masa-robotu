// Masa Robotu - Romantic mode implementation
#include "romantic_mode.h"
#include "sound.h"
#include "lcd_display.h"
#include "oled_face.h"

// Aura Lee - George R. Poulton, 1861 (public domain; chosen by the user)
static const Note auraLee[] PROGMEM = {
  {784,400},{1047,400},{988,400},{1047,400},{1175,400},{880,400},{1175,800},
  {1047,400},{988,400},{880,400},{988,400},{1047,1600},
  {784,400},{1047,400},{988,400},{1047,400},{1175,400},{880,400},{1175,800},
  {1047,400},{988,400},{880,400},{988,400},{1047,1600},{0,600},
};
#define AURA_LEE_NOTES (sizeof(auraLee) / sizeof(auraLee[0]))

// The messages are in personal.h (private); personal_example.h holds placeholders.
#define PERSONAL_ROMANTIC_MESSAGES
#include "personal_select.h"
#define MESSAGE_COUNT (sizeof(romanticMessages) / sizeof(romanticMessages[0]))

static bool active = false;
static int8_t lastMessage = -1;

static void typeRandomMessage() {
  uint8_t i;
  do {
    i = random(MESSAGE_COUNT);
  } while (MESSAGE_COUNT > 1 && (int8_t)i == lastMessage);   // never the same twice in a row
  lastMessage = i;
  lcdTypewriterStart(reinterpret_cast<const __FlashStringHelper*>(
      (const char*)pgm_read_ptr(&romanticMessages[i])));
}

void playAuraLee() {
  soundPlay(auraLee, AURA_LEE_NOTES, true);
}

void romanticStart() {
  lcdBacklight(true);
  typeRandomMessage();
  playAuraLee();
  faceHeartStart();
  active = true;
}

void romanticNextMessage() {
  if (!active) return;
  typeRandomMessage();   // the melody is left alone and keeps playing
}

void romanticStop() {
  if (!active) return;
  active = false;
  soundStop();
  lcdTypewriterStop();
  faceHeartStop();
}
