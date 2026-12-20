// Masa Robotu - IR remote layer implementation
// IRremote.hpp is included only in this file (single translation unit rule).

#include <Arduino.h>

#define RAW_BUFFER_LENGTH 100   // Stage 2 decision: enough for NEC (32 bits)
#define IR_USE_AVR_TIMER1       // tone() uses Timer2, so IR was moved to Timer1
#define NO_LED_FEEDBACK_CODE    // feedback LED is unused; drops its code (~100 bytes)
#define DECODE_NEC              // NEC protocol only
#include <IRremote.hpp>

#include "ir_remote.h"
#include "pins.h"

#define IR_DEBOUNCE_MS 500

static uint16_t repeatGuardMs = IR_DEBOUNCE_MS;
static unsigned long lastAcceptTime = 0;

void irSetRepeatGuard(uint16_t ms) {
  repeatGuardMs = ms;
}
static bool firstKey = true;

void irBegin() {
  IrReceiver.begin(IR_PIN, DISABLE_LED_FEEDBACK);
}

// NEC command table (master document, section 6.2)
static Key commandToKey(uint8_t command) {
  switch (command) {
    case 0x45: return KEY_1;
    case 0x46: return KEY_2;
    case 0x47: return KEY_3;
    case 0x44: return KEY_4;
    case 0x40: return KEY_5;
    case 0x43: return KEY_6;
    case 0x07: return KEY_7;
    case 0x15: return KEY_8;
    case 0x09: return KEY_9;
    case 0x19: return KEY_0;
    case 0x16: return KEY_STAR;
    case 0x0D: return KEY_HASH;
    case 0x18: return KEY_UP;
    case 0x5A: return KEY_RIGHT;
    case 0x08: return KEY_LEFT;
    case 0x52: return KEY_DOWN;
    case 0x1C: return KEY_OK;
  }
  return KEY_UNKNOWN;
}

// --- Held keys (only where requested, e.g. alarm setup) ---
// While a key is held, the remote sends a "repeat" packet every ~110 ms.
#define HOLD_DELAY_MS   400   // fast stepping starts after holding this long
#define HOLD_GAP_MS     250   // a gap this long between packets ends the hold
static Key heldKey = KEY_NONE;
static unsigned long pressTime = 0;
static unsigned long lastPacketTime = 0;
static bool repeatSeen = false;

Key irRead() {
  if (!IrReceiver.decode()) return KEY_NONE;

  IRData& data = IrReceiver.decodedIRData;
  Key result = KEY_NONE;
  unsigned long now = millis();

  bool isRepeat = (data.flags & IRDATA_FLAGS_IS_REPEAT) != 0;
  if (data.protocol == NEC) {
    if (!isRepeat) {
      result = commandToKey(data.command);
    } else if (heldKey != KEY_NONE && now - lastPacketTime < HOLD_GAP_MS) {
      repeatSeen = true;          // the same key is still held
      lastPacketTime = now;
    }
  }
  IrReceiver.resume();

  if (result == KEY_NONE) return KEY_NONE;

  if (!firstKey && now - lastAcceptTime < repeatGuardMs) return KEY_NONE;
  firstKey = false;
  lastAcceptTime = now;
  heldKey = result;
  pressTime = now;
  lastPacketTime = now;
  repeatSeen = false;
  return result;
}

Key irHeldKey() {
  if (!repeatSeen) return KEY_NONE;
  repeatSeen = false;
  if (millis() - pressTime < HOLD_DELAY_MS) return KEY_NONE;
  return heldKey;
}

// Key names for the serial debug output only
const __FlashStringHelper* keyName(Key k) {
  switch (k) {
    case KEY_1: return F("1");
    case KEY_2: return F("2");
    case KEY_3: return F("3");
    case KEY_4: return F("4");
    case KEY_5: return F("5");
    case KEY_6: return F("6");
    case KEY_7: return F("7");
    case KEY_8: return F("8");
    case KEY_9: return F("9");
    case KEY_0: return F("0");
    case KEY_STAR: return F("*");
    case KEY_HASH: return F("#");
    case KEY_UP: return F("UP");
    case KEY_RIGHT: return F("RIGHT");
    case KEY_LEFT: return F("LEFT");
    case KEY_DOWN: return F("DOWN");
    case KEY_OK: return F("OK");
    case KEY_UNKNOWN: return F("UNKNOWN");
    default: return F("-");
  }
}
