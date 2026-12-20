// Masa Robotu - OLED facial expressions implementation
// Eye shape (user decisions 2026-11-27): filled round eyes with pupils.
// The whole eye is lit; the pupil inside is an unlit (black) disc that moves.
#include "oled_face.h"
#include "pins.h"
#include "fast_i2c.h"

// A0/A1 fast software I2C (fast_i2c.cpp). Before: U8G2_..._SW_I2C (~620 ms/frame)
// The U8g2 C API is used instead of the C++ class: the class pulls in the
// Print/text code (~2 KB) even though nothing is ever printed on the OLED.
static u8g2_t oled;

// --- Eye style (2026-11-28) ---
//   1: filled round eyes with pupils (the first approved style)
//   2: same eyes + a light glint inside the pupil ("anime" eyes)
//   3: rounded-square "robot" eyes with a square pupil (trial)
//   4: tall oval eyes without pupils; the whole eye moves when looking (trial)
// Changing the number is enough to switch; every effect works with every style.
// User decision (2026-11-28): style 2 (glinting anime eyes).
// The other styles are excluded with #if and cost no flash.
#ifndef EYE_STYLE
#define EYE_STYLE 2
#endif
#define OVAL_RX       12      // style 4: horizontal radius of the oval eye
#define SQUARE_CORNER 6       // style 3: corner radius of the eyes
#define SQUARE_PUPIL  7       // style 3: half side of the square pupil
#define GLINT_R       3       // radius of the glint
#define GLINT_DX      3       // glint offset from the pupil center (up-right)
#define GLINT_DY      3

// --- Eye geometry ---
#define EYE_LEFT_X    36
#define EYE_RIGHT_X   92
#define EYE_Y         32
#define EYE_R         22      // eye radius (fully open)
#define PUPIL_R       8       // pupil radius
#define LOOK_MAX      11      // maximum pupil offset
#define GLIDE_STEP    2       // pixels per frame when gliding
#define LOOK_VERTICAL 9       // pupil offset when looking up/down
#define LOOK_MS       3000    // how long an arrow-key look lasts

enum EyeShape : uint8_t { EYE_CLOSED, EYE_OPEN, EYE_WINK };   // WINK: right eye closed

static EyeShape shape = EYE_CLOSED;
static uint8_t openness = 0;   // vertical radius: 0 (closed) .. EYE_R (fully open)
static int8_t pupil = 0;       // horizontal pupil offset
static int8_t eyeY = EYE_Y;    // vertical center of the eyes (bounces when dancing)
static int8_t pupilY = 0;      // vertical pupil offset (arrow-key look)
static uint16_t lastDrawMs = 0;

static void drawEye(int16_t cx, bool rightEye) {
#if EYE_STYLE == 4
  // Oval eye: the look direction moves the eye itself
  cx += pupil;
  if (shape == EYE_CLOSED || openness < 2 || (shape == EYE_WINK && rightEye)) {
    u8g2_DrawBox(&oled, cx - OVAL_RX, eyeY - 1, 2 * OVAL_RX + 1, 3);   // closed-eye line
    return;
  }
  u8g2_DrawFilledEllipse(&oled, cx, eyeY, OVAL_RX, openness, U8G2_DRAW_ALL);
  return;
#endif
  if (shape == EYE_CLOSED || openness < 2 || (shape == EYE_WINK && rightEye)) {
    u8g2_DrawBox(&oled, cx - EYE_R, eyeY - 1, 2 * EYE_R + 1, 3);   // closed-eye line
    return;
  }
#if EYE_STYLE == 3
  // Square robot eye: height = 2 * openness (grows vertically when opening/closing)
  {
    uint8_t h = 2 * openness;
    uint8_t r = (h >= 2 * (SQUARE_CORNER + 1)) ? SQUARE_CORNER : (h >= 4 ? h / 2 - 1 : 0);
    if (r > 0) u8g2_DrawRBox(&oled, cx - EYE_R, eyeY - openness, 2 * EYE_R, h, r);
    else u8g2_DrawBox(&oled, cx - EYE_R, eyeY - openness, 2 * EYE_R, h);
    // Square pupil (unlit), never outside the eye
    uint8_t ph = (h > 2 * SQUARE_PUPIL + 6) ? 2 * SQUARE_PUPIL : (h > 10 ? h - 6 : 0);
    if (ph >= 4) {
      u8g2_SetDrawColor(&oled, 0);
      u8g2_DrawRBox(&oled, cx + pupil - SQUARE_PUPIL, eyeY - ph / 2, 2 * SQUARE_PUPIL, ph, ph >= 8 ? 3 : 1);
      u8g2_SetDrawColor(&oled, 1);
    }
  }
  return;
#endif
  // Filled (lit) eye: with a small openness the eye looks half closed
  u8g2_DrawFilledEllipse(&oled, cx, eyeY, EYE_R, openness, U8G2_DRAW_ALL);
  // Pupil (unlit) once the eye is open enough; never outside the eye
  if (openness >= 5) {
    u8g2_SetDrawColor(&oled, 0);
    uint8_t ry = (openness >= PUPIL_R + 3) ? PUPIL_R : openness - 3;
    u8g2_DrawFilledEllipse(&oled, cx + pupil, eyeY + pupilY, PUPIL_R, ry, U8G2_DRAW_ALL);
    u8g2_SetDrawColor(&oled, 1);
#if EYE_STYLE == 2
    // Small glint at the upper right of the pupil when the eye is fully open
    if (openness >= PUPIL_R + 3) {
      u8g2_DrawDisc(&oled, cx + pupil + GLINT_DX, eyeY + pupilY - GLINT_DY, GLINT_R, U8G2_DRAW_ALL);
    }
#endif
  }
}

static void draw() {
  unsigned long start = millis();
  u8g2_FirstPage(&oled);
  do {
    drawEye(EYE_LEFT_X, false);
    drawEye(EYE_RIGHT_X, true);
  } while (u8g2_NextPage(&oled));
  lastDrawMs = (uint16_t)(millis() - start);
}

// --- Effect steps (PROGMEM) ---
struct Step {
  uint8_t shape;
  uint8_t openness;
  int8_t pupil;
  uint16_t duration;  // ms
};

// Wake-up: closed -> slow opening -> curious look (left, right) -> center
static const Step wakeUpSteps[] PROGMEM = {
  {EYE_CLOSED, 0, 0, 700},
  {EYE_OPEN, 3, 0, 110}, {EYE_OPEN, 7, 0, 110}, {EYE_OPEN, 11, 0, 110},
  {EYE_OPEN, 15, 0, 110}, {EYE_OPEN, 19, 0, 110},
  {EYE_OPEN, EYE_R, 0, 600},
  {EYE_OPEN, EYE_R, -4, 60}, {EYE_OPEN, EYE_R, -8, 60},
  {EYE_OPEN, EYE_R, -LOOK_MAX, 800},                       // look left
  {EYE_OPEN, EYE_R, -4, 60}, {EYE_OPEN, EYE_R, 4, 60},
  {EYE_OPEN, EYE_R, 8, 60},
  {EYE_OPEN, EYE_R, LOOK_MAX, 800},                        // look right
  {EYE_OPEN, EYE_R, 6, 60}, {EYE_OPEN, EYE_R, 2, 60},
  {EYE_OPEN, EYE_R, 0, 800},
};

// Short peek while asleep: open -> left -> right -> center -> close
static const Step peekSteps[] PROGMEM = {
  {EYE_OPEN, 8, 0, 80}, {EYE_OPEN, 15, 0, 80},
  {EYE_OPEN, EYE_R, 0, 500},
  {EYE_OPEN, EYE_R, -6, 60},
  {EYE_OPEN, EYE_R, -LOOK_MAX, 700},
  {EYE_OPEN, EYE_R, 0, 60},
  {EYE_OPEN, EYE_R, LOOK_MAX, 700},
  {EYE_OPEN, EYE_R, 4, 60},
  {EYE_OPEN, EYE_R, 0, 400},
  {EYE_OPEN, 15, 0, 80}, {EYE_OPEN, 8, 0, 80},
  {EYE_CLOSED, 0, 0, 10},
};

// Falling asleep: slow closing
static const Step closeSteps[] PROGMEM = {
  {EYE_OPEN, EYE_R, 0, 300},
  {EYE_OPEN, 16, 0, 140}, {EYE_OPEN, 11, 0, 140}, {EYE_OPEN, 6, 0, 140},
  {EYE_OPEN, 3, 0, 140},
  {EYE_CLOSED, 0, 0, 10},
};

// Waking from sleep: quick opening
static const Step openSteps[] PROGMEM = {
  {EYE_OPEN, 8, 0, 80}, {EYE_OPEN, 15, 0, 80},
  {EYE_OPEN, EYE_R, 0, 10},
};

// Wink (user decision 2026-11-28)
static const Step winkSteps[] PROGMEM = {
  {EYE_OPEN, EYE_R, 0, 150},
  {EYE_WINK, EYE_R, 0, 450},
  {EYE_OPEN, EYE_R, 0, 10},
};

// Key 3: thinking look while deciding (left-right-left-right-center)
static const Step thinkSteps[] PROGMEM = {
  {EYE_OPEN, EYE_R, -LOOK_MAX, 250}, {EYE_OPEN, EYE_R, LOOK_MAX, 250},
  {EYE_OPEN, EYE_R, -LOOK_MAX, 250}, {EYE_OPEN, EYE_R, LOOK_MAX, 250},
  {EYE_OPEN, EYE_R, 0, 300},
};

#define STEP_COUNT(d) (sizeof(d) / sizeof(d[0]))

// --- State ---
enum FaceState : uint8_t { F_EFFECT, F_NORMAL, F_SLEEP, F_DANCE, F_READING, F_HEART, F_LOOK };
static FaceState state = F_NORMAL;
static FaceState afterEffect = F_NORMAL;

static const Step* effect = nullptr;
static uint8_t effectStepCount = 0, effectStep = 0;
static unsigned long stepStart = 0;
static uint16_t stepDuration = 0;

// Normal mode: the pupils glide to a target, then wait
static int8_t pupilTarget = 0;
static unsigned long nextMove = 0;

static unsigned long sleepStart = 0;
static unsigned long nextSleepPeek = 0;    // measured from the start of sleep (ms)

static void applyStep() {
  Step s;
  memcpy_P(&s, &effect[effectStep], sizeof(Step));
  shape = (EyeShape)s.shape;
  openness = s.openness;
  pupil = s.pupil;
  stepDuration = s.duration;
  stepStart = millis();
  draw();
}

static void startEffect(const Step* e, uint8_t n, FaceState after) {
  effect = e;
  effectStepCount = n;
  effectStep = 0;
  afterEffect = after;
  state = F_EFFECT;
  pupilY = 0;
  applyStep();
}

static void pickNewTarget() {
  // Left, center or right; never the same place twice in a row
  int8_t target;
  do {
    target = (int8_t)(random(3) - 1) * LOOK_MAX;
  } while (target == pupilTarget);
  pupilTarget = target;
}

static void effectDone() {
  state = afterEffect;
  if (state == F_NORMAL) {
    shape = EYE_OPEN;
    openness = EYE_R;
    draw();
    pupilTarget = pupil;
    nextMove = millis() + random(800, 2000);
  } else if (state == F_SLEEP) {
    shape = EYE_CLOSED;
    openness = 0;
    pupil = 0;
    draw();
  }
}

void faceBegin() {
  u8g2_Setup_sh1106_i2c_128x64_noname_1(&oled, U8G2_R0, fastI2cByte, u8x8_gpio_and_delay_arduino);
  u8g2_InitDisplay(&oled);
  u8g2_ClearDisplay(&oled);
  u8g2_SetPowerSave(&oled, 0);
  u8g2_SetContrast(&oled, 255);
  randomSeed(analogRead(A2));  // A2 is a free pin: seed for randomness
  shape = EYE_CLOSED;
  openness = 0;
  pupil = 0;
  draw();
}

void faceWakeUp() {
  startEffect(wakeUpSteps, STEP_COUNT(wakeUpSteps), F_NORMAL);
}

bool faceIsBusy() {
  return state == F_EFFECT;
}

void faceSleep() {
  sleepStart = millis();
  nextSleepPeek = 30000UL;
  startEffect(closeSteps, STEP_COUNT(closeSteps), F_SLEEP);
}

void faceWakeFromSleep() {
  startEffect(openSteps, STEP_COUNT(openSteps), F_NORMAL);
}

void faceWink() {
  startEffect(winkSteps, STEP_COUNT(winkSteps), F_NORMAL);
}

void faceThink() {
  startEffect(thinkSteps, STEP_COUNT(thinkSteps), F_NORMAL);
}

uint16_t faceLastDrawMs() {
  return lastDrawMs;
}

// Night rest: turns the OLED fully off (power saving) / on
void facePower(bool on) {
  u8g2_SetPowerSave(&oled, on ? 0 : 1);
  if (!on) {
    state = F_SLEEP;              // no drawing at all while it is off
    sleepStart = millis();
    nextSleepPeek = 0xFFFFFFFFUL;
    shape = EYE_CLOSED;
    openness = 0;
    pupil = 0;
  }
}

// --- Music mode: eyes that bounce with the notes (user decision 2026-11-28) ---
#define DANCE_BOUNCE   5    // how far the eyes jump up (pixels)
#define DANCE_PUPIL    7    // pupils swing left and right with the beat
static uint8_t danceStep = 0;

void faceDanceStart() {
  state = F_DANCE;
  pupilY = 0;
  shape = EYE_OPEN;
  openness = EYE_R;
  pupil = 0;
  eyeY = EYE_Y;
  danceStep = 0;
  draw();
}

void faceDanceBeat() {
  if (state != F_DANCE) return;
  danceStep++;
  eyeY = (danceStep & 1) ? EYE_Y - DANCE_BOUNCE : EYE_Y;     // jump/land on every note
  pupil = (danceStep & 2) ? DANCE_PUPIL : -DANCE_PUPIL;      // switch side every two notes
  draw();
}

// --- Romantic mode: beating heart eyes (user decision 2026-11-28) ---
// Heart = two discs + a triangle pointing down. The size switches between two
// values so it "beats". One frame is drawn per beat (~90 ms).
#define HEART_Y        24
#define HEART_BEAT_MS  450
static uint8_t heartR = 9;
static unsigned long lastHeartBeat = 0;

static void drawHeart(int16_t cx, uint8_t r) {
  u8g2_DrawDisc(&oled, cx - r, HEART_Y, r, U8G2_DRAW_ALL);
  u8g2_DrawDisc(&oled, cx + r, HEART_Y, r, U8G2_DRAW_ALL);
  // Bottom triangle from horizontal lines (U8g2 drawTriangle added ~2 KB flash + a RAM buffer)
  uint8_t height = 2 * r + 3;
  for (uint8_t i = 0; i <= height; i++) {
    int16_t halfWidth = (int16_t)(2 * r) * (height - i) / height;
    u8g2_DrawHLine(&oled, cx - halfWidth, HEART_Y + 2 + i, 2 * halfWidth + 1);
  }
}

static void drawHearts() {
  unsigned long start = millis();
  u8g2_FirstPage(&oled);
  do {
    drawHeart(EYE_LEFT_X, heartR);
    drawHeart(EYE_RIGHT_X, heartR);
  } while (u8g2_NextPage(&oled));
  lastDrawMs = (uint16_t)(millis() - start);
}

void faceHeartStart() {
  state = F_HEART;
  heartR = 9;
  lastHeartBeat = millis();
  drawHearts();
}

void faceHeartStop() {
  if (state != F_HEART) return;
  eyeY = EYE_Y;
  pupil = 0;
  afterEffect = F_NORMAL;
  effectDone();
}

// --- Arrow keys in normal mode: the eyes look that way (user decision 2026-12-19) ---
// The look lasts 3 s, then the eyes start wandering on their own again.
void faceLook(int8_t dirX, int8_t dirY) {
  state = F_LOOK;
  shape = EYE_OPEN;
  openness = EYE_R;
  eyeY = EYE_Y;
  pupil = dirX * LOOK_MAX;
  pupilY = dirY * LOOK_VERTICAL;
  stepStart = millis();
  draw();
}

// --- 4 / Hypnosis game: rings flowing outward in the eyes (2026-12-19) ---
// frame grows by 1 per call; the rings move one ring width every 4 frames.
// The state is set to F_DANCE: faceUpdate leaves it alone, faceDanceStop restores normal.
#define HYPNOSIS_RING  4
void faceHypnosis(uint8_t frame) {
  state = F_DANCE;
  uint8_t shift = frame % HYPNOSIS_RING;
  uint8_t color = (frame / HYPNOSIS_RING) & 1;
  u8g2_FirstPage(&oled);
  do {
    for (uint8_t e = 0; e < 2; e++) {
      int16_t cx = e ? EYE_RIGHT_X : EYE_LEFT_X;
      uint8_t k = 0;
      for (int8_t r = EYE_R + shift; r > 0; r -= HYPNOSIS_RING, k++) {
        u8g2_SetDrawColor(&oled, (k + color) & 1);
        u8g2_DrawDisc(&oled, cx, EYE_Y, r, U8G2_DRAW_ALL);
      }
    }
  } while (u8g2_NextPage(&oled));
  u8g2_SetDrawColor(&oled, 1);
}

// --- Chat mode: a right-to-left look as if reading (user decision 2026-11-28) ---
// The pupils slowly move from the right of the screen to the left, then jump
// back to the right and repeat (like reading a line).
#define READING_STEP_MS  250
static unsigned long lastReadingStep = 0;

void faceReadingStart() {
  state = F_READING;
  pupilY = 0;
  shape = EYE_OPEN;
  openness = EYE_R;
  eyeY = EYE_Y;
  pupil = LOOK_MAX;
  lastReadingStep = millis();
  draw();
}

void faceReadingStop() {
  if (state != F_READING) return;
  pupil = 0;
  afterEffect = F_NORMAL;
  effectDone();
}

void faceDanceStop() {
  if (state != F_DANCE) return;
  eyeY = EYE_Y;
  pupil = 0;
  afterEffect = F_NORMAL;
  effectDone();
}

void faceUpdate() {
  unsigned long now = millis();

  if (state == F_EFFECT) {
    if (now - stepStart >= stepDuration) {
      effectStep++;
      if (effectStep >= effectStepCount) effectDone();
      else applyStep();
    }
    return;
  }

  if (state == F_NORMAL) {
    if (pupil != pupilTarget) {
      // Smooth glide: GLIDE_STEP pixels per frame
      if (pupil < pupilTarget) pupil = min((int8_t)(pupil + GLIDE_STEP), pupilTarget);
      else pupil = max((int8_t)(pupil - GLIDE_STEP), pupilTarget);
      draw();
      if (pupil == pupilTarget) nextMove = now + random(1200, 3000);
    } else if ((long)(now - nextMove) >= 0) {
      pickNewTarget();
    }
    return;
  }

  if (state == F_DANCE) return;   // the dance is driven from outside by the notes

  if (state == F_LOOK) {          // arrow-key look: back to normal wandering after 3 s
    if (now - stepStart >= LOOK_MS) {
      pupilY = 0;
      afterEffect = F_NORMAL;
      effectDone();
    }
    return;
  }

  if (state == F_HEART) {
    if (now - lastHeartBeat >= HEART_BEAT_MS) {
      lastHeartBeat = now;
      heartR = (heartR == 9) ? 7 : 9;   // beat: grow / shrink
      drawHearts();
    }
    return;
  }

  if (state == F_READING) {
    if (now - lastReadingStep >= READING_STEP_MS) {
      lastReadingStep = now;
      pupil -= GLIDE_STEP;
      if (pupil < -LOOK_MAX) pupil = LOOK_MAX;   // end of the line: back to the right
      draw();
    }
    return;
  }

  // F_SLEEP: short peeks at 30, 60, 120, 240, 480 ... seconds
  if (now - sleepStart >= nextSleepPeek) {
    if (nextSleepPeek < 0x40000000UL) nextSleepPeek *= 2;
    else nextSleepPeek = 0xFFFFFFFFUL;  // avoid overflow
    startEffect(peekSteps, STEP_COUNT(peekSteps), F_SLEEP);
  }
}
