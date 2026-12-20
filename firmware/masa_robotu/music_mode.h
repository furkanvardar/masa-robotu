// Masa Robotu - Music mode (key 9)
// User decisions (2026-11-28):
//  - 9: enter / leave music mode. Right: next song, Left: previous song.
//    Other keys are silently ignored (master doc 7.6).
//  - Songs play in order and the list wraps around at the end.
//  - LCD: "Müzik Modu  n/6" on the top row, the song name on the bottom row.
//  - OLED: eyes that bounce with the notes.
//  - Everything keeps going without key presses (no sleep, LCD backlight on).
//  - Songs (user choice 2026-11-28, public domain works):
//    Für Elise, Turkish March, Ode to Joy, Korobeiniki, Canon, In the Hall of the Mountain King.
#pragma once
#include <Arduino.h>
#include "ir_remote.h"

void musicStart();
void musicStop();
void musicKey(Key k);        // only KEY_RIGHT / KEY_LEFT
void musicUpdate();          // in loop(), right after soundUpdate()
