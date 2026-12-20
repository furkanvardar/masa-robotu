// Masa Robotu - 4: Game menu (user decision 2026-12-19)
// LCD: "Oyunlar" / "< Refleks >". Right/Left picks a game, OK starts it, # exits.
// Games: Reflex race, Memory game, Hypnosis, Hot potato (no high score is kept).
#pragma once
#include <Arduino.h>
#include "ir_remote.h"

void gamesStart();          // opens the menu
bool gamesKey(Key k);       // handles a key; returns true when the games are left
void gamesUpdate();         // call every loop() iteration
void gamesStop();           // external interruption (alarm, timeout): restores the eyes
