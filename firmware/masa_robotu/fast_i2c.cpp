// Masa Robotu - Fast software I2C implementation (write only, for the OLED)
#include "fast_i2c.h"
#include "pins.h"
#include <avr/io.h>

// A0 = PC0 (SDA), A1 = PC1 (SCL). Must match pins.h.
static_assert(OLED_SDA == A0 && OLED_SCL == A1,
              "fast_i2c: OLED pins are assumed to be A0/A1 (PORTC 0/1)");

#define SDA_BIT _BV(0)
#define SCL_BIT _BV(1)

// Open-drain emulation: LOW = output/0, HIGH = release (input + internal pull-up).
// Single-bit sbi/cbi instructions are atomic and leave the other PORTC pins alone.
static inline void sdaLow() { PORTC &= ~SDA_BIT; DDRC |= SDA_BIT; }
static inline void sdaRelease() { DDRC &= ~SDA_BIT; PORTC |= SDA_BIT; }
static inline void sclLow() { PORTC &= ~SCL_BIT; DDRC |= SCL_BIT; }
static inline void sclRelease() { DDRC &= ~SCL_BIT; PORTC |= SCL_BIT; }

// ~1.5 us: gives the line time to rise through the pull-up resistors
static inline void settle() { __builtin_avr_delay_cycles(24); }
// ~1 us data hold time: SDA must not change right after SCL falls.
// Test t02d (2026-11-27): without a hold time the OLED showed nothing;
// 0.5 / 1 / 2 us all worked, 1 us was chosen as the safe value.
static inline void hold() { __builtin_avr_delay_cycles(16); }

static void startCondition() {
  sdaRelease(); settle();
  sclRelease(); settle();
  sdaLow(); settle();
  sclLow(); hold();
}

static void stopCondition() {
  sdaLow(); settle();
  sclRelease(); settle();
  sdaRelease(); settle();
}

static void writeByte(uint8_t b) {
  for (uint8_t i = 0; i < 8; i++) {
    if (b & 0x80) sdaRelease(); else sdaLow();
    settle();
    sclRelease(); settle();
    sclLow(); hold();
    b <<= 1;
  }
  // ACK bit: release SDA and clock once (the answer is not checked, same as U8g2)
  sdaRelease(); settle();
  sclRelease(); settle();
  sclLow(); hold();
}

extern "C" uint8_t fastI2cByte(u8x8_t* u8x8, uint8_t msg, uint8_t argInt, void* argPtr) {
  switch (msg) {
    case U8X8_MSG_BYTE_INIT:
      sdaRelease();
      sclRelease();
      break;
    case U8X8_MSG_BYTE_SET_DC:
      break;
    case U8X8_MSG_BYTE_START_TRANSFER:
      startCondition();
      writeByte(u8x8_GetI2CAddress(u8x8));   // 0x78 = 0x3C << 1
      break;
    case U8X8_MSG_BYTE_SEND: {
      uint8_t* p = (uint8_t*)argPtr;
      while (argInt--) writeByte(*p++);
      break;
    }
    case U8X8_MSG_BYTE_END_TRANSFER:
      stopCondition();
      break;
    default:
      return 0;
  }
  return 1;
}
