# MIDI Chord Display

Plug in a MIDI keyboard, play, and see the chord: its name, inversion and notes on a
small keyboard. Runs on a Seeed XIAO RP2040. No computer needed.

![The e-paper version on a breadboard, showing a C major chord](images/first-working-build.jpg)

## Two versions

| Folder | Display | Status |
| ------ | ------- | ------ |
| `MidiChordDisplay` | Waveshare 2.9" e-Paper Module (296 x 128, black/white) | Working, tested with a 5-pin MIDI keyboard |
| `ChordDisplayColor` | 3.5" IPS, ST7796, SPI (480 x 320, color) | Compiles; not yet run on the real display |

Both use the same MIDI input circuit and the same chord names. The rest of this page is
about the e-paper version and the MIDI input. The color version has its own
[README](ChordDisplayColor/README.md) with its wiring, which is different: its power
goes to 5V.

![Screens drawn by the color version's own code](images/color-screens.png)

## E-paper wiring

Go by the labels printed on the display board, not by wire colour.

| Display | XIAO | Note |
| ------- | ---- | ---- |
| VCC  | 3V3 | Not 5V: older boards (before Rev 2.1) take 3.3 V only |
| GND  | GND | |
| DIN  | D10 | SPI MOSI |
| CLK  | D8  | SPI SCK |
| CS   | D1  | |
| DC   | D2  | |
| RST  | D3  | |
| BUSY | D0  | |

BS selector on the back: **0 / 4-wire SPI**.
D7 is the MIDI input (see below). D4-D6 stay free.

## Getting MIDI in

Both inputs are always active.

**USB, from the Mac (no extra parts).** The XIAO shows up as a MIDI device called
"Chord Display". Open `midi-bridge.html` in Chrome, press Connect, and it passes
everything from your keyboard to the display. No keyboard at hand? The page
has an on-screen piano that works the same way. Your VisualKeyboard page can stay open
at the same time. Close the Serial Monitor or leave it open; either is fine.

**5-pin DIN, standalone.** A keyboard's MIDI OUT through one 6N139:

| From | To |
| ---- | -- |
| DIN pin 4 | 220 ohm, then 6N139 pin 2 |
| DIN pin 5 | 6N139 pin 3 |
| 1N4148 across 6N139 pins 2 and 3 | stripe (cathode) on pin 2 |
| 6N139 pin 8 | XIAO 5V |
| 6N139 pin 5 | XIAO GND |
| 6N139 pin 6 | XIAO D7, and 390 ohm from there to **3V3** (never to 5V) |
| 6N139 pin 7 | leave open (first thing to experiment with if notes are missed) |
| 100 nF capacitor | across 6N139 pins 8 and 5 |
| DIN pin 2 (shield) | not connected |

If you already have the 6N139 input stage from another build, use it: its output goes
to D7, as long as its pull-up goes to 3V3.

Behaviour: the last chord stays on screen when you let go; the sustain pedal counts
as in the browser version; single notes are ignored (`MIN_NOTES`).

## Arduino IDE setup

1. Settings > Additional boards manager URLs:
   `https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json`
2. Boards Manager: install "Raspberry Pi Pico/RP2040/RP2350" (Earle Philhower).
   Choose the board "Seeed XIAO RP2040" from that package, not from Seeed's own.
   Leave Tools > USB Stack on "Pico SDK".
3. Library Manager: install **GxEPD2** and accept its dependencies (Adafruit GFX).

If the port does not appear: hold B, plug in USB, release, upload again.

## Order of work

1. **Look at the back of the display.** "V2" label: V2. No label: V1.
2. **Run Waveshare's demo**: `epd2in9` (V1) or `epd2in9_V2` (V2). These are the
   original demos; only the pin assignments were changed. Unplug it once it works,
   because the demo keeps refreshing the panel.
3. **Run `MidiChordDisplay`.** Set `PANEL_VERSION` at the top to 1 or 2.
   It shows Cmaj7. In the Serial Monitor (115200 baud, "New Line"), type:
   - `C4 E4 G4 Bb4` or `60 64 67 70` for any notes
   - `demo` for a short progression
   - `flat`, `sharp`, `clear`
   - `speed 0` to `speed 3` (V1 panel): chord changes while you play. Higher is faster and paler.
   - `clean 0` to `clean 2` (V1 panel): ghost removal. 0 off, 1 a short blink when you hold a
     chord or pause, 2 a blink on every chord change.
   - `contrast 0` to `contrast 3` (V1 panel): the clean redraw after a 15 s pause.
   Put the values you like in `#define SPEED`, `#define CLEAN` and `#define CONTRAST` at the top of the sketch.

## If it does not work

| Symptom | Check |
| ------- | ----- |
| "Busy Timeout!" in the Serial Monitor | BUSY, RST, VCC wiring; BS selector; then the other PANEL_VERSION |
| Waveshare demo shows nothing and never continues | Same: the V1 demo waits on BUSY forever |
| DIN MIDI does nothing | Press the 6N139 firmly into the breadboard: legs that are not fully in look fine from above |
| Still nothing | Upload `MidiInTest` and play. It prints every MIDI byte that reaches D7 |
| `MidiInTest` shows 0 bytes | Swap DIN pins 4 and 5 (they mirror between front and solder side) |
| Refreshes, but garbled or faint | The other PANEL_VERSION |

## Files

- `ChordEngine.h`: the browser app's `detect()` in plain C++. No Arduino code in it, so it can move to the Cardputer.
- `MidiInput.h`: MIDI parsing, held notes and sustain pedal. Also free of Arduino code.
- `PanelV1.h/.cpp`: V1 display driver, copied from GxEPD2 (GPL-3.0) with adjustable contrast.
- `ChordView.h`: draws the screen on any Adafruit_GFX surface.
- `MidiInTest`: test sketch for the 5-pin input. Prints what arrives at D7.
- `midi-bridge.html`: passes MIDI from the keyboard to the display through Chrome.
- `MidiChordDisplay.ino`: pins, refresh policy, serial commands.

On the keyboard: solid = a key being held; small ring = the same chord tone in another octave.

## License

Copyright (C) 2026 Antonio Cardoso

GNU General Public License v3.0, see [LICENSE](LICENSE). You can use, change and share
this project. If you share a changed version, share its source code under the same license.

Parts by others keep their own terms:

- `epd2in9` and `epd2in9_V2`: Waveshare's demos, under the permission notice in their files.
- `PanelV1.h/.cpp`: adapted from GxEPD2 by Jean-Marc Zingg, GPL-3.0.
- `ChordDisplayColor/Fonts.h`: made from Liberation Sans, SIL Open Font License
  (`ChordDisplayColor/FONT-LICENSE.txt`).
