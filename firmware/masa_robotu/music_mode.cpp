// Masa Robotu - Music mode implementation
#include "music_mode.h"
#include "sound.h"
#include "lcd_display.h"
#include "oled_face.h"

// --- Note frequencies (Hz). The buzzer sounds best between 500 and 2100 Hz. ---
#define R    0
#define C5   523
#define D5   587
#define E5   659
#define F5   698
#define F5s  740
#define G5   784
#define G5s  831
#define A5   880
#define B5   988
#define C6   1047
#define C6s  1109
#define D6   1175
#define D6s  1245
#define E6   1319
#define F6   1397
#define F6s  1480
#define G6   1568
#define G6s  1661
#define A6   1760
#define A6s  1865
#define B6   1976
#define C7   2093

// =====================================================================
// Songs (public domain works, chosen by the user)
// =====================================================================

// 1) Für Elise - Beethoven (opening section)
static const Note furElise[] PROGMEM = {
  {E6,150},{D6s,150},{E6,150},{D6s,150},{E6,150},{B5,150},{D6,150},{C6,150},
  {A5,300},{R,150},{C5,150},{E5,150},{A5,150},
  {B5,300},{R,150},{E5,150},{G5s,150},{B5,150},
  {C6,300},{R,150},{E5,150},
  {E6,150},{D6s,150},{E6,150},{D6s,150},{E6,150},{B5,150},{D6,150},{C6,150},
  {A5,300},{R,150},{C5,150},{E5,150},{A5,150},
  {B5,300},{R,150},{E5,150},{C6,150},{B5,150},
  {A5,600},{R,600},
};

// 2) Turkish March (Rondo alla Turca) - Mozart (opening, twice)
static const Note turkishMarch[] PROGMEM = {
  {B5,110},{A5,110},{G5s,110},{A5,110},{C6,220},{R,220},
  {D6,110},{C6,110},{B5,110},{C6,110},{E6,220},{R,220},
  {F6,110},{E6,110},{D6s,110},{E6,110},{B6,110},{A6,110},{G6s,110},{A6,110},
  {B6,110},{A6,110},{G6s,110},{A6,110},{C7,440},{R,440},
  {B5,110},{A5,110},{G5s,110},{A5,110},{C6,220},{R,220},
  {D6,110},{C6,110},{B5,110},{C6,110},{E6,220},{R,220},
  {F6,110},{E6,110},{D6s,110},{E6,110},{B6,110},{A6,110},{G6s,110},{A6,110},
  {B6,110},{A6,110},{G6s,110},{A6,110},{C7,440},{R,600},
};

// 3) Ode to Joy (Ode an die Freude) - Beethoven
static const Note odeToJoy[] PROGMEM = {
  {E6,300},{E6,300},{F6,300},{G6,300},{G6,300},{F6,300},{E6,300},{D6,300},
  {C6,300},{C6,300},{D6,300},{E6,300},{E6,450},{D6,150},{D6,600},
  {E6,300},{E6,300},{F6,300},{G6,300},{G6,300},{F6,300},{E6,300},{D6,300},
  {C6,300},{C6,300},{D6,300},{E6,300},{D6,450},{C6,150},{C6,600},{R,600},
};

// 4) Korobeiniki - Russian folk song (known as the Tetris theme)
static const Note korobeiniki[] PROGMEM = {
  {E6,300},{B5,150},{C6,150},{D6,300},{C6,150},{B5,150},
  {A5,300},{A5,150},{C6,150},{E6,300},{D6,150},{C6,150},
  {B5,450},{C6,150},{D6,300},{E6,300},
  {C6,300},{A5,300},{A5,300},{R,300},
  {R,150},{D6,300},{F6,150},{A6,300},{G6,150},{F6,150},
  {E6,450},{C6,150},{E6,300},{D6,150},{C6,150},
  {B5,300},{B5,150},{C6,150},{D6,300},{E6,300},
  {C6,300},{A5,300},{A5,300},{R,600},
};

// 5) Canon - Pachelbel
static const Note canon[] PROGMEM = {
  {F6s,500},{E6,500},{D6,500},{C6s,500},{B5,500},{A5,500},{B5,500},{C6s,500},
  {D6,500},{C6s,500},{B5,500},{A5,500},{G5,500},{F5s,500},{G5,500},{E5,500},
  {D6,250},{F6s,250},{A6,250},{G6,250},{F6s,250},{D6,250},{F6s,250},{E6,250},
  {D6,250},{B5,250},{D6,250},{A5,250},{G5,250},{B5,250},{A5,250},{G5,250},
  {F5s,1000},{R,600},
};

// 6) In the Hall of the Mountain King (Peer Gynt) - Grieg; the second round is faster
// (user choice 2026-11-28)
static const Note mountainKing[] PROGMEM = {
  {B5,200},{C6s,200},{D6,200},{E6,200},{F6s,200},{D6,200},{F6s,400},
  {F6,200},{C6s,200},{F6,400},{E6,200},{C6,200},{E6,400},
  {B5,200},{C6s,200},{D6,200},{E6,200},{F6s,200},{D6,200},{F6s,200},{B6,200},
  {A6,200},{F6s,200},{D6,200},{F6s,200},{A6,800},
  {B5,130},{C6s,130},{D6,130},{E6,130},{F6s,130},{D6,130},{F6s,260},
  {F6,130},{C6s,130},{F6,260},{E6,130},{C6,130},{E6,260},
  {B5,130},{C6s,130},{D6,130},{E6,130},{F6s,130},{D6,130},{F6s,130},{B6,130},
  {A6,130},{F6s,130},{D6,130},{F6s,130},{A6,520},{R,600},
};

// Names shown on the LCD (UTF-8, in Turkish; a capital Ö shows as O)
static const char name1[] PROGMEM = "Für Elise";
static const char name2[] PROGMEM = "Türk Marşı";
static const char name3[] PROGMEM = "Neşeye Övgü";
static const char name4[] PROGMEM = "Korobeiniki";
static const char name5[] PROGMEM = "Kanon";
static const char name6[] PROGMEM = "Da\u011f Kral\u0131 Salonu";

struct Song {
  const Note* notes;
  uint8_t noteCount;
  const char* name;
};

#define NOTE_COUNT(d) (uint8_t)(sizeof(d) / sizeof(d[0]))

// Songs written by the user (melodies\*.txt -> tools\melody_converter.ps1)
#if __has_include("user_songs.h")
#include "user_songs.h"
#endif
#ifndef USER_SONGS
#define USER_SONGS
#endif

static const Song songs[] PROGMEM = {
  USER_SONGS                   // the user's songs come first in the list
  {furElise, NOTE_COUNT(furElise), name1},
  {turkishMarch, NOTE_COUNT(turkishMarch), name2},
  {odeToJoy, NOTE_COUNT(odeToJoy), name3},
  {korobeiniki, NOTE_COUNT(korobeiniki), name4},
  {canon, NOTE_COUNT(canon), name5},
  {mountainKing, NOTE_COUNT(mountainKing), name6},
};
#define SONG_COUNT (sizeof(songs) / sizeof(songs[0]))

// --- State ---
static bool active = false;
static uint8_t songIndex = 0;
static uint16_t lastNote = 0;

static void startSong() {
  Song s;
  memcpy_P(&s, &songs[songIndex], sizeof(Song));
  soundPlay(s.notes, s.noteCount, false);
  lastNote = soundNoteCounter();

  lcdPrintLine(0, F("Müzik Modu"));
  // "n/N" (at most 99 songs), right-aligned
  char no[6];
  uint8_t i = 0, sn = songIndex + 1, total = SONG_COUNT;
  if (sn >= 10) no[i++] = '0' + sn / 10;
  no[i++] = '0' + sn % 10;
  no[i++] = '/';
  if (total >= 10) no[i++] = '0' + total / 10;
  no[i++] = '0' + total % 10;
  no[i] = '\0';
  lcdPrintRam(0, 16 - i, no, i);
  lcdPrintLine(1, reinterpret_cast<const __FlashStringHelper*>(s.name));
}

void musicStart() {
  active = true;
  songIndex = 0;
  faceDanceStart();
  startSong();
}

void musicStop() {
  if (!active) return;
  active = false;
  soundStop();
  faceDanceStop();
}

void musicKey(Key k) {
  if (!active) return;
  if (k == KEY_RIGHT) songIndex = (songIndex + 1) % SONG_COUNT;
  else if (k == KEY_LEFT) songIndex = (songIndex + SONG_COUNT - 1) % SONG_COUNT;
  else return;
  startSong();
}

void musicUpdate() {
  if (!active) return;

  // Song finished: go to the next one (the list wraps around)
  if (!soundIsPlaying()) {
    songIndex = (songIndex + 1) % SONG_COUNT;
    startSong();
    return;
  }

  // A new note started: the eyes bounce (drawn right at the start of the note,
  // so the ~90 ms frame does not delay the next note)
  uint16_t n = soundNoteCounter();
  if (n != lastNote) {
    lastNote = n;
    faceDanceBeat();
  }
}
