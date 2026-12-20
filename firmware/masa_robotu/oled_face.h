// Masa Robotu - OLED facial expressions (SH1106, U8g2 page buffer)
// User decisions (2026-11-27): stay well inside the limits, few expressions;
// round eyes with pupils.
//  - Power-up (wake-up): the eyes open slowly -> curious look (left, right, center)
//  - Normal mode: the pupils glide left and right for as long as normal mode lasts
//  - Sleep: eyes closed; at the 30th, 60th, 120th, 240th, 480th ... second of
//    sleep (doubling each time) the eyes open, look around and close again
// Drawn with U8g2 drawing calls instead of bitmaps (uses little flash).
#pragma once
#include <Arduino.h>

void faceBegin();
void faceUpdate();           // call every loop() iteration

void faceWakeUp();           // power-up effect
bool faceIsBusy();           // is an effect (wake-up etc.) playing
void faceSleep();
void faceWakeFromSleep();
void faceWink();             // OK key: the right eye winks (was key 2 on 2026-11-28)
void faceThink();            // key 3: looks left and right while "deciding"
// Arrow keys (2026-12-19): the eyes look in the given direction (-1/0/1),
// back to normal after 3 s
void faceLook(int8_t dirX, int8_t dirY);
// 4 / Hypnosis: rings flowing in the eyes; one frame per call (frame counter
// incremented by the caller). Exit with faceDanceStop
void faceHypnosis(uint8_t frame);

uint16_t faceLastDrawMs();   // draw time of the last frame (for testing)
void facePower(bool on);     // night rest: turns the OLED fully off / on

// Music mode: eyes that bounce with the notes (user decision 2026-11-28)
void faceDanceStart();
void faceDanceBeat();        // called on every new note (draws a frame, ~90 ms)
void faceDanceStop();        // back to the normal look

// Romantic mode: beating heart eyes (user decision 2026-11-28)
void faceHeartStart();
void faceHeartStop();        // back to the normal look

// Chat mode: a right-to-left look as if reading (user decision 2026-11-28)
void faceReadingStart();
void faceReadingStop();      // back to the normal look
