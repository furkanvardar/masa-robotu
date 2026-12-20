// Masa Robotu - 16x2 LCD manager
// - Turkish characters (user decision 2026-11-27): lowercase ç ğ ı ö ş ü,
//   uppercase İ and ❤ are custom characters; uppercase Ç Ğ Ö Ş Ü -> C G O S U.
// - Texts are UTF-8 strings stored in flash with F("...").
// - '\n' moves to the second row, '|' starts a new screen in the typewriter effect.
// - Typewriter effect: 100 ms per character, 1 s between screens (master doc 6.6).
#pragma once
#include <Arduino.h>

bool lcdBegin();                                    // false if the LCD is not found
void lcdUpdate();                                   // call every loop() iteration

void lcdPrint(const __FlashStringHelper* text);     // clears the screen and prints at once
// Clears one row (0 or 1) and prints immediately, starting at the given column
void lcdPrintLine(uint8_t row, const __FlashStringHelper* text, uint8_t startCol = 0);
// Prints plain ASCII text from RAM (numbers, clock etc.) at the given position and
// pads it with spaces up to 'width' characters. Does not clear the row (no flicker).
// 0xDF is the degree sign.
void lcdPrintRam(uint8_t row, uint8_t startCol, const char* text, uint8_t width);

void lcdTypewriterStart(const __FlashStringHelper* text);
bool lcdTypewriterDone();
void lcdTypewriterStop();

void lcdBacklight(bool on);
void lcdDisplay(bool on);   // night rest: turns the LCD picture fully off / on
