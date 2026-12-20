// Masa Robotu - IR remote layer
// Rules (master document, section 10):
//  - 500 ms debounce: keys arriving within 500 ms of an accepted key are ignored
//  - Held-key (repeat) packets are not counted as new commands
//  - Non-NEC or corrupted signals are silently ignored
#pragma once
#include <Arduino.h>

enum Key : uint8_t {
  KEY_NONE = 0,
  KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9, KEY_0,
  KEY_STAR,     // *
  KEY_HASH,     // #
  KEY_UP, KEY_RIGHT, KEY_LEFT, KEY_DOWN,
  KEY_OK,
  KEY_UNKNOWN   // valid NEC, but not in the table
};

void irBegin();
Key irRead();                                  // KEY_NONE if there is no new key
// Held key: if a key has been held for more than 400 ms, returns it on every
// repeat packet (~110 ms), otherwise KEY_NONE. Must be called every loop.
// Only used where fast stepping is wanted (e.g. alarm setup).
Key irHeldKey();
// Minimum time between two accepted keys (default 500 ms; shorter in piano mode)
void irSetRepeatGuard(uint16_t ms);
const __FlashStringHelper* keyName(Key k);
