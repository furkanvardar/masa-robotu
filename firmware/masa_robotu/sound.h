// Masa Robotu - Sound player (buzzer, non-blocking: never uses delay)
#pragma once
#include <Arduino.h>

// One note: frequency (Hz, 0 = rest) and duration (ms). Arrays live in PROGMEM.
struct Note {
  uint16_t freq;
  uint16_t duration;
};

void soundBegin();
void soundUpdate();                       // call every loop() iteration

// Melody: a note array in PROGMEM. loop = true restarts it at the end.
// If called while a short beep is playing, the melody starts after the beep.
void soundPlay(const Note* melody, uint8_t noteCount, bool loop);
void soundStop();                         // stops everything, melody and beep
bool soundIsPlaying();                    // melody playing or waiting to start

// Short confirmation beep (interrupts the current melody)
void soundBeep(uint16_t freq, uint16_t duration);

// Increments every time a new (non-silent) melody note starts.
// Used for the dancing eyes in music mode.
uint16_t soundNoteCounter();
