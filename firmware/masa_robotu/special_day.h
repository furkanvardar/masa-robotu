// Masa Robotu - Special days (stage 6, user decisions 2026-11-28)
//  - The dates and messages are in personal.h (private). Entry 0 is the
//    birthday (Happy Birthday melody), the others play Aura Lee.
//  - Beating heart eyes on the OLED. The melody loops until OK is pressed;
//    only OK works meanwhile.
//  - Starts at midnight 00:00 (user decision). That night, rest is postponed
//    until OK; if OK is pressed before 08:00 the robot goes to rest.
//  - When OK is pressed, "done" for that year is written to EEPROM: it does not
//    come back if power is lost the same day; if power is lost before OK it
//    shows again; it runs again on the same date next year.
//
// EEPROM addresses (the alarm uses 0-3):
//   4, 5, 6 ...: one byte per special day -> last completed year - 2000
#pragma once
#include <Arduino.h>
#include "sensors.h"

// Returns the number (0-2) of the special day that should start today, or -1.
// Day/month are passed in (so a fake date can be used for testing).
int8_t specialDayPending(uint8_t day, uint8_t month, uint8_t hour, uint16_t year);

void specialDayStart(int8_t no);
void specialDayComplete(uint16_t year);   // OK: saves and turns sound/face off
void specialDayStop();                    // stops without saving (e.g. the alarm rang)

void specialDayClearRecords();            // testing only
