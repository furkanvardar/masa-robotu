// Masa Robotu - Sensors implementation
#include "sensors.h"
#include "pins.h"
#include <ThreeWire.h>
#include <RtcDS1302.h>

// User decision (2026-11-28): a small DHT11 reader to save flash (~1.7 KB; all
// floating point code disappears). If it causes trouble, delete this line to
// go back to the Adafruit DHT library.
#define DHT_SMALL

static ThreeWire rtcWire(RTC_DAT, RTC_CLK, RTC_RST);  // (IO, SCLK, CE)
static RtcDS1302<ThreeWire> rtc(rtcWire);

#ifndef DHT_SMALL
#include <DHT.h>
static DHT dht(DHT_PIN, DHT11);
#endif

#define RTC_READ_MS 250
#define DHT_FIRST_READ_MS 2000   // gives the sensor time to get ready after power-up

static RtcDateTime currentTime;
static bool timeValid = false;
static unsigned long lastRtcRead = 0;

static uint32_t dhtInterval = 20000UL;
static unsigned long lastDhtRead = 0;
static bool dhtFirstReadDone = false;
static bool dhtValid = false;
static int16_t lastTempTenths = 0;    // in 0.1 C (25.9 C -> 259)
static uint8_t lastHumidity = 0;      // %
static uint8_t readingCount = 0;

static void rtcRead() {
  currentTime = rtc.GetDateTime();
  timeValid = currentTime.IsValid();
  lastRtcRead = millis();
}

#ifdef DHT_SMALL
// Small DHT11 reader: no floating point math.
// Protocol: 18+ ms LOW start signal, the sensor answers 80 us LOW + 80 us HIGH,
// then 40 bits follow; a HIGH of ~27 us is a 0, ~70 us is a 1.
static bool dht11Read(int16_t& tempTenths, uint8_t& hum) {
  uint8_t data[5] = {0, 0, 0, 0, 0};
  pinMode(DHT_PIN, OUTPUT);
  digitalWrite(DHT_PIN, LOW);
  delay(20);
  pinMode(DHT_PIN, INPUT_PULLUP);

  noInterrupts();
  bool ok = pulseIn(DHT_PIN, HIGH, 300) != 0;           // 80 us answer pulse
  for (uint8_t i = 0; ok && i < 40; i++) {
    unsigned long us = pulseIn(DHT_PIN, HIGH, 200);
    if (us == 0) { ok = false; break; }
    data[i / 8] <<= 1;
    if (us > 45) data[i / 8] |= 1;
  }
  interrupts();

  if (!ok) return false;
  if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4]) return false;
  hum = data[0];
  tempTenths = (int16_t)(data[2] & 0x7F) * 10 + (data[3] % 10);
  if (data[3] & 0x80) tempTenths = -tempTenths;
  return true;
}
#endif

static void dhtRead() {
#ifdef DHT_SMALL
  int16_t t;
  uint8_t h;
  dhtValid = dht11Read(t, h);
  if (dhtValid) {
    lastTempTenths = t;
    lastHumidity = h;
  }
#else
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  dhtValid = !(isnan(h) || isnan(t));
  if (dhtValid) {
    lastHumidity = (uint8_t)(h + 0.5f);
    lastTempTenths = (int16_t)(t * 10.0f + (t >= 0 ? 0.5f : -0.5f));
  }
#endif
  dhtFirstReadDone = true;
  lastDhtRead = millis();
  readingCount++;
}

void sensorsBegin() {
  rtc.Begin();
#ifndef DHT_SMALL
  dht.begin();
#endif
  rtcRead();
  lastDhtRead = millis();
}

void dhtSetInterval(uint32_t ms) {
  dhtInterval = ms;
}

void sensorsUpdate() {
  unsigned long now = millis();
  if (now - lastRtcRead >= RTC_READ_MS) rtcRead();

  uint32_t wait = dhtFirstReadDone ? dhtInterval : DHT_FIRST_READ_MS;
  if (now - lastDhtRead >= wait) dhtRead();
}

void clockReadNow() { rtcRead(); }   // after deep sleep (millis may have stopped)
const RtcDateTime& clockNow() { return currentTime; }
bool clockIsValid() { return timeValid; }
bool dhtHasRead() { return dhtFirstReadDone; }
bool dhtIsValid() { return dhtValid; }
int16_t temperatureTenths() { return lastTempTenths; }
uint8_t humidity() { return lastHumidity; }
uint8_t dhtReadingCount() { return readingCount; }
