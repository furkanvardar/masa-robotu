// Masa Robotu - Sensors: DS1302 RTC (read only) and DHT11
// The RTC is NEVER set by this code (master doc 6.3).
#pragma once
#include <Arduino.h>
#include <RtcUtility.h>     // must come before RtcDateTime.h (countof)
#include <RtcDateTime.h>

void sensorsBegin();
void sensorsUpdate();                    // call every loop() iteration

void dhtSetInterval(uint32_t ms);        // normal: 20000, sleep: 120000

const RtcDateTime& clockNow();           // last date/time read
void clockReadNow();                     // reads the RTC immediately (night rest)
bool clockIsValid();

bool dhtHasRead();                       // at least one reading was attempted
bool dhtIsValid();                       // last reading succeeded
int16_t temperatureTenths();             // in 0.1 C (25.9 C -> 259)
uint8_t humidity();                      // %
uint8_t dhtReadingCount();               // increments on every new reading (screen refresh)
