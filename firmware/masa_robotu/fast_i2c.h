// Masa Robotu - Fast software I2C for the OLED (A0 = SDA, A1 = SCL)
// Why: U8g2's built-in software I2C calls pinMode() and delayMicroseconds(5)
// for every bit, so one OLED frame took ~620 ms. This driver toggles the pins
// directly through the port registers (PORTC/DDRC).
// Pins unchanged: user decision (2026-11-27), the OLED stays on A0/A1.
#pragma once
#include <U8g2lib.h>

// U8x8 byte callback, passed to u8g2_Setup_...() in oled_face.cpp
extern "C" uint8_t fastI2cByte(u8x8_t* u8x8, uint8_t msg, uint8_t argInt, void* argPtr);
