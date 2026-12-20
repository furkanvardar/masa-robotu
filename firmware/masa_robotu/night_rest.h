// Masa Robotu - Night rest 00:00-08:00 (stage 7)
// User decisions (master doc 9, 2026-11-28):
//  - At 00:00 the LCD (picture + backlight) and the OLED turn off, sound and
//    sensor reads stop, and the CPU goes into power-down sleep.
//  - The watchdog wakes it every 8 s to check the time on the RTC.
//  - The remote does nothing at night (full rest).
//  - At 08:00 it wakes up with sound, like at power-up.
//  - If the alarm is set inside the rest hours it rings; once silenced, rest resumes.
//  - On a special day night, rest only starts after OK is pressed.
//  - If power comes back at night, the rest continues.
#pragma once
#include <Arduino.h>

#define NIGHT_END_HOUR 8         // 00:00 - 07:59 is rest time

void nightRestEnter();           // turns the screens off and stops the sound
void nightRestSleep();           // puts the CPU into ~8 s power-down sleep
void nightRestExit();            // turns the screens back on (wake-up effect is elsewhere)
