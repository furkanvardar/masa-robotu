// Masa Robotu - Pin definitions (single source of truth)
// Source: master document, section 3 (updated 2026-11-27)
// Pins are only changed with the user's approval.
#pragma once

// Digital pins
#define IR_PIN      2   // IR receiver OUT
#define BUZZER_PIN  3   // Passive buzzer (tone)
#define DHT_PIN     4   // DHT11 DATA
#define RTC_CLK     5   // DS1302 CLK
#define RTC_DAT     6   // DS1302 DAT / I/O
#define RTC_RST     7   // DS1302 RST / CE

// Analog pins
#define OLED_SDA    A0  // SH1106 OLED, software I2C
#define OLED_SCL    A1
// A4 / A5: 16x2 I2C LCD (hardware I2C, uses the Wire library)

// Free: D8-D13, A2, A3
