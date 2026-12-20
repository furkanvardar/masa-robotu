// Masa Robotu - Chat mode (key 0)
// User decisions (2026-11-28):
//  - Pressing 0 picks one of the user's 13 messages at random (never the same
//    one twice in a row) and types it silently on the LCD.
//  - When typing ends it stays on screen for 10 s, then normal mode returns.
//  - # closes the mode at once; other keys are silently ignored.
//  - OLED: the eyes move right to left as if reading.
#pragma once
#include <Arduino.h>

void chatStart();
void chatStop();
bool chatUpdate();          // true if the mode ended by itself
