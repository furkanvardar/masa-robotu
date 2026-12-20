// Masa Robotu - Sound player implementation
// tone() uses Timer2, which is why the IR receiver was moved to Timer1 (ir_remote.cpp).
#include "sound.h"
#include "pins.h"

static const Note* melody = nullptr;
static uint8_t melodyNoteCount = 0;
static uint8_t noteIndex = 0;
static bool melodyLoops = false;
static bool melodyActive = false;
static bool melodyPending = false;       // starts when the current beep ends
static unsigned long noteStart = 0;
static uint16_t noteDuration = 0;

static uint16_t noteCounter = 0;

// Robot "speech" (key 4) was removed on 2026-12-19; key 4 is now the game menu.

static bool beepActive = false;
static unsigned long beepStart = 0;
static uint16_t beepDuration = 0;

static void startNote() {
  Note n;
  memcpy_P(&n, &melody[noteIndex], sizeof(Note));
  noteDuration = n.duration;
  noteStart = millis();
  if (n.freq > 0) {
    // Play 90% of the duration and stay silent for 10% so notes don't blur together
    tone(BUZZER_PIN, n.freq, (unsigned long)n.duration * 9UL / 10UL);
    noteCounter++;
  } else {
    noTone(BUZZER_PIN);
  }
}

void soundBegin() {
  pinMode(BUZZER_PIN, OUTPUT);
  noTone(BUZZER_PIN);
}

void soundPlay(const Note* m, uint8_t noteCount, bool loop) {
  if (m == nullptr || noteCount == 0) return;
  melody = m;
  melodyNoteCount = noteCount;
  melodyLoops = loop;
  noteIndex = 0;
  if (beepActive) {
    melodyActive = false;
    melodyPending = true;
  } else {
    melodyPending = false;
    melodyActive = true;
    startNote();
  }
}

void soundStop() {
  melodyActive = false;
  melodyPending = false;
  beepActive = false;
  noTone(BUZZER_PIN);
}

uint16_t soundNoteCounter() {
  return noteCounter;
}

bool soundIsPlaying() {
  return melodyActive || melodyPending;
}

void soundBeep(uint16_t freq, uint16_t duration) {
  soundStop();
  beepActive = true;
  beepStart = millis();
  beepDuration = duration;
  tone(BUZZER_PIN, freq, duration);
}

void soundUpdate() {
  unsigned long now = millis();

  if (beepActive) {
    if (now - beepStart >= beepDuration) {
      beepActive = false;
      if (melodyPending) {
        melodyPending = false;
        melodyActive = true;
        noteIndex = 0;
        startNote();
      }
    }
    return;
  }

  if (!melodyActive) return;

  if (now - noteStart >= noteDuration) {
    noteIndex++;
    if (noteIndex >= melodyNoteCount) {
      if (!melodyLoops) {
        melodyActive = false;
        noTone(BUZZER_PIN);
        return;
      }
      noteIndex = 0;
    }
    startNote();
  }
}
