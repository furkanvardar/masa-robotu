// Masa Robotu - Romantic mode (hidden: * + secret code)
// User decisions (2026-11-28):
//  - Hidden entry: first *, then the secret code (personal.h) within 5 s.
//    A wrong code does nothing.
//  - Starts right away: a random personal message (never the same twice in a row) is
//    typed silently, Aura Lee plays in a loop, the OLED shows beating heart eyes.
//  - No time limit: the mode stays on until the user leaves it.
//  - OK: a new random message (no beep, the melody is not interrupted).
//  - #: leave the mode. Other keys (including *) are silently ignored.
#pragma once
#include <Arduino.h>

void romanticStart();
void romanticNextMessage();   // OK key
void romanticStop();

// Plays Aura Lee in a loop (also used by special days; one copy in flash)
void playAuraLee();
