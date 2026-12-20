// Masa Robotu - Night rest implementation
#include "night_rest.h"
#include <avr/sleep.h>
#include <avr/wdt.h>
#include "sound.h"
#include "lcd_display.h"
#include "oled_face.h"

// The watchdog is used in interrupt mode only (it never resets the board)
ISR(WDT_vect) {
  wdt_disable();
}

void nightRestEnter() {
  soundStop();
  lcdTypewriterStop();
  lcdBacklight(false);
  lcdDisplay(false);
  facePower(false);
}

void nightRestSleep() {
  // Note: with serial output enabled, the caller must call Serial.flush() first
  cli();
  MCUSR &= ~_BV(WDRF);
  WDTCSR = _BV(WDCE) | _BV(WDE);        // change enable
  WDTCSR = _BV(WDIE) | _BV(WDP3) | _BV(WDP0);   // ~8 s, interrupt only
  sei();
  set_sleep_mode(SLEEP_MODE_PWR_DOWN);
  sleep_enable();
  sleep_cpu();                          // woken up by the WDT interrupt
  sleep_disable();
}

void nightRestExit() {
  lcdDisplay(true);
  lcdBacklight(true);
  facePower(true);
}
