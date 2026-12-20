# Masa Robotu

A desktop companion robot built on an **Arduino UNO**. It has animated OLED
eyes, a 16×2 LCD "chest screen", an IR remote, a buzzer, a real-time clock and
a temperature/humidity sensor, all inside a parametrically designed,
3D-printed enclosure.

*Masa Robotu* is Turkish for "desk robot". The firmware is written in English;
the texts the robot shows on its screen are in Turkish.

<p align="center">
  <img src="photos/front.jpg" alt="Masa Robotu showing temperature and humidity" width="420">
</p>

<p align="center">
  <img src="photos/games_menu.jpg" alt="Game menu on the LCD" width="260">
  <img src="photos/three_quarter.jpg" alt="Three-quarter view" width="260">
  <img src="photos/side.jpg" alt="Side view with the arm and ear" width="260">
</p>
<p align="center"><em>Game menu · three-quarter view · side view</em></p>

## Features

- **Animated eyes.** The pupils wander on their own, wink on OK and follow the
  arrow keys. The eyes also dance to music, turn into beating hearts and show
  hypnosis rings.
- **Info screen.** The LCD alternates between time/date and
  temperature/humidity every 5 seconds.
- **Music mode.** Plays six public-domain pieces: Für Elise, Rondo alla Turca,
  Ode to Joy, Korobeiniki, Canon in D and In the Hall of the Mountain King.
  You can add your own songs as text files.
- **Piano.** Keys 1–8 play one octave (C6–C7).
- **Stopwatch** with start/stop and reset.
- **Daily alarm.** Set with the remote and stored in EEPROM. Holding a key
  steps the value quickly.
- **Games:**
  - *Reflex race:* times your reaction in ms and corrects for the IR decoding
    delay.
  - *Memory:* repeat a growing sequence of directions over 6 levels.
  - *Hypnosis:* rings flow through the eyes.
  - *Hot potato:* the tick-tock speeds up until it goes "BUM!".
- **Heads or tails** and random engineering jokes.
- **Sleep.**
  - After 1 minute without a key press the eyes close. They peek around after
    30, 60, 120… seconds.
  - The LCD backlight turns off after 30 minutes and the OLED after 1 hour.
- **Night rest (00:00–08:00).**
  - Both screens turn off and the MCU enters power-down sleep.
  - The watchdog wakes it every 8 s to check the clock.
  - At 08:00 it wakes up with its wake-up animation. The alarm still rings at
    night.
- **Hidden features with personal content.** These are a message mode, a
  days-together counter and special-day greetings. Their content lives in a
  private file; see [Personal content](#personal-content).

### Remote control

| Key | Function |
|---|---|
| OK | Wink |
| Arrow keys | The eyes look that way for 3 s |
| 0 | Random joke, typed on the LCD |
| 3 | Heads or tails |
| 4 | Game menu (Left/Right selects a game, OK starts it) |
| 6 | Stopwatch (OK start/stop, Down reset) |
| 7 | Alarm setup (Left/Right field, Up/Down value, OK save) |
| 8 | Piano (1–8) |
| 9 | Music (Left/Right previous/next song) |
| # | Leaves any mode |

## Hardware

| Part | Notes |
|---|---|
| Arduino UNO (ATmega328P) | 32 KB flash, 2 KB SRAM |
| 1.3" OLED 128×64, SH1106, I²C | the eyes |
| 16×2 LCD with I²C backpack (PCF8574, 0x27) | the chest screen |
| DS1302 RTC module + CR2032 | keeps the time without power |
| DHT11 | temperature and humidity |
| IR receiver (38 kHz) + NEC remote | 17 keys |
| Passive buzzer | all sounds and melodies |
| 5 V / 1 A USB supply | |

| Pin | Connection |
|---|---|
| D2 | IR receiver OUT |
| D3 | Buzzer + |
| D4 | DHT11 DATA |
| D5 / D6 / D7 | DS1302 CLK / DAT / RST |
| A0 / A1 | OLED SDA / SCL (software I²C) |
| A4 / A5 | LCD SDA / SCL (hardware I²C) |

## Engineering notes

The whole firmware has to fit into an ATmega328P. It uses **29,948 of
32,256 bytes of flash** and **1,162 of 2,048 bytes of SRAM**. These are the
main decisions behind that:

**Flash budget**
- The OLED is driven through the U8g2 **C API** instead of its C++ class. The
  class pulls in about 2 KB of text-printing code that the eyes never use.
- `LiquidCrystal_I2C` replaced `hd44780`, saving about 2.7 KB.
- A small DHT11 reader without floating-point math replaced the Adafruit
  library, saving about 1.7 KB.
- Serial debug output is compiled out with a single switch (`DEBUG_MODE`).
  `snprintf`/`dtostrf` are replaced by tiny formatting helpers.
- All texts, melodies and tables are stored in `PROGMEM`.

**Fast OLED.** The OLED sits on its own software I²C bus (A0/A1). U8g2's
generic software I²C calls `pinMode()` and `delayMicroseconds()` for every
bit, which took about 620 ms per frame. A small register-level driver
(`fast_i2c.cpp`) brings that down to about 90 ms. Testing showed that the
display needs a ~1 µs data hold time after each clock edge.

**Timer conflict.** `tone()` uses Timer2, which is also IRremote's default
timer, so the IR receiver was moved to Timer1.

**Non-blocking design.** Every mode is a `millis()`-based state machine. The
only blocking wait is the DHT11's 20 ms start pulse.

**IR input**
- Keys are debounced with a 500 ms window.
- NEC repeat packets turn a held key into fast stepping.
- The reflex game subtracts the ~70 ms it takes to decode a key press.

**Turkish text on an HD44780.** A UTF-8 decoder maps ç ğ ı ö ş ü İ and ❤ to
the LCD's eight custom glyphs. Messages are typed character by character and
can span several screens.

**Low power at night.** The night rest uses `SLEEP_MODE_PWR_DOWN`, with the
watchdog in interrupt-only mode as an 8-second wake-up timer.

**EEPROM care.** Settings are written only when saved, and only through
`EEPROM.update()`.

## Repository layout

```
firmware/masa_robotu/   Arduino sketch (one module per feature)
  masa_robotu.ino       modes, key handling, main loop
  oled_face.*           eye animations (U8g2 C API)
  fast_i2c.*            register-level software I²C for the OLED
  lcd_display.*         LCD, UTF-8 Turkish characters, typewriter effect
  ir_remote.*           NEC remote: debounce, held keys
  sound.*               non-blocking buzzer player
  sensors.*             DS1302 RTC (read only) and DHT11
  music_mode.*, games.*, alarm.*, night_rest.*, chat_mode.*,
  romantic_mode.*, special_day.*
  personal_example.h    placeholder personal content (see below)
enclosure/              parametric enclosure: Python script, STLs, images
photos/                 photos of the finished robot
tools/                  melody converter
melodies/               melody text files (example included)
```

## Building the firmware

1. Install the **Arduino AVR Boards** core (tested with 1.8.8).
2. Install these libraries (tested versions):
   - IRremote 4.7.1
   - U8g2 2.36.19
   - LiquidCrystal I2C 1.1.2 (Frank de Brabander)
   - Rtc by Makuna 2.5.0
3. Open `firmware/masa_robotu/masa_robotu.ino` in the Arduino IDE and upload it
   to an Arduino UNO, or use the CLI:

   ```
   arduino-cli compile --fqbn arduino:avr:uno firmware/masa_robotu
   arduino-cli upload  --fqbn arduino:avr:uno -p <port> firmware/masa_robotu
   ```

The firmware only reads the RTC and never sets it. To set the clock once, use
the `DS1302_Simple` example that comes with the Rtc by Makuna library.

## Personal content

The robot was made as a personal gift, so its private messages, dates and
secret code are kept out of this repository. `personal_select.h` decides which
file the firmware uses:

- `personal.h`, if it exists. It is ignored by git and is never published.
- Otherwise `personal_example.h`, which has placeholder texts, so the firmware
  still builds as it is.

To add your own content, copy `personal_example.h` to `personal.h` and edit
it. LCD texts use `\n` for the second row and `|` for a new screen, with at
most 16 characters per row.

## Adding songs

1. Write a song as a text file in `melodies/`, one note per line in solfège
   (`Do Re Mi …`) with its length. `EXAMPLE_ode_to_joy.txt` explains the
   format.
2. Run the converter:

   ```
   powershell -ExecutionPolicy Bypass -File tools\melody_converter.ps1
   ```

3. It generates `firmware/masa_robotu/user_songs.h`. Your songs appear first
   in music mode.

## Enclosure

The enclosure is designed in Python with
[manifold3d](https://github.com/elalish/manifold), and every dimension is a
parameter at the top of `enclosure/desk_robot_enclosure.py`.

![Enclosure render](enclosure/render.png)

- The robot has a rounded head and body; the assembled size is about
  18 × 12 × 21 cm.
- The head and body shells split into front and back halves that slide
  together on a lip with a 0.25 mm gap.
- The script checks automatically that each part is a single body, lies flat
  on the bed, fits a 215 mm printer and that the halves do not overlap.

```
pip install numpy manifold3d matplotlib
python enclosure/desk_robot_enclosure.py --stl
```

![Print orientation](enclosure/print_layout.png)

**Parts.** There are 11 STL files in `enclosure/stl/`, already oriented for
printing:

- front and back halves of the body and the head
- face panel (black)
- cheeks (pink)
- ears, arms, feet and antenna
- neck ring

**Print settings (PLA).** 0.2 mm layers, 3 walls, 15 % infill. Supports are
usually not needed. Use a brim for the antenna and the back halves. The whole
robot takes about 0.5 kg of PLA.

**Assembly.** The LCD, IR receiver and OLED are glued in from the inside. The
Arduino sits on the floor of the body with its USB port facing the opening in
the back. The DHT11 goes behind the vents on the right side and the buzzer
behind the holes on the left. Glue on the decorations and push the neck ring
into the body before putting the head on top.
