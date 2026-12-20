// Masa Robotu - Daily alarm
// User decisions (2026-11-28):
//  - Set with the remote: key 7 in normal mode opens the setup screen.
//      Right / Left : switch between hour -> minute -> state (On/Off)
//      Up / Down    : change the selected value
//      OK : save and exit,  # : exit without saving
//      Exits without saving after 30 s without a key press
//  - The setting is stored in EEPROM (survives power loss). Written only on OK.
//  - Rings every day at the same time (when the state is On).
//  - Classic beep-beep sound; any key silences it, it stops by itself after 2 min.
//
// EEPROM addresses (0-3 are reserved for the alarm):
//   0: signature (0xA1), 1: hour, 2: minute, 3: on(1)/off(0)
#pragma once
#include <Arduino.h>
#include "ir_remote.h"
#include "sensors.h"

void alarmBegin();                        // loads the setting from EEPROM (setup)

void alarmSetupStart();
bool alarmSetupKey(Key k);                // true when setup is over (saved/cancelled)
void alarmSetupUpdate();                  // blinks the selected field

bool alarmIsDue(const RtcDateTime& t);    // true the first time the alarm minute arrives
void alarmRingStart();
bool alarmRingUpdate();                   // true if it stopped by itself after 2 min
void alarmSilence();
