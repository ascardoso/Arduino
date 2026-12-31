# Chord Display Color

Shows the chord you play over MIDI on a 3.5" 480 x 320 IPS screen, with each chord tone in its own color.

**Status:** drawing and chord names tested on a computer, and compiled for the XIAO RP2040. Not yet run on the real display.

## Parts
- Seeed XIAO RP2040
- 3.5" IPS SPI display, ST7796 (LCDWiki MSP3525 or MSP3526)
- The same 6N139 MIDI input as the e-paper version, unchanged (D7)

## Display wiring

| Display | XIAO |
|---|---|
| VCC | **5V** (not 3V3) |
| GND | GND |
| LCD_CS | D1 |
| LCD_RST | D3 |
| LCD_RS | D2 |
| SDI (MOSI) | D10 |
| SCK | D8 |
| LED | D0 |

Leave SDO, the CTP pins and SD_CS empty. Wire with USB unplugged.

## What the keyboard shows
Always two octaves, so the keys stay large: the two that hold the most notes. The strip above it is
the whole piano. Its brighter part is what the keyboard shows, and each held note has a colored mark.

## Upload
1. Keep all the files in a folder named `ChordDisplayColor` and open `ChordDisplayColor.ino`.
2. Board: **Seeed XIAO RP2040**. No display library to install.
3. Upload. The screen lights up and shows Cmaj7.

## Settings at the top of the sketch
`BRIGHTNESS`, `FLATS`, `FLIPPED`, `SPI_MHZ`. The colors are at the top of `ChordScreen.h`.

## Serial Monitor commands (115200)
- `C4 E4 G4 Bb4`: show these notes
- `demo`, `clear`, `flat`, `sharp`
- `light 5` to `light 100`: brightness
- `flip`: turn the picture upside down
- `mhz 16`: slower display signal
Typed settings are lost on reset.

## If the picture is wrong
| You see | Do this |
|---|---|
| White background, like a photo negative | type `invert` |
| The root is blue instead of orange | type `bgr` |
| Upside down | type `flip` |
| Stray dots or lines | type `mhz 16`, and use shorter wires |
| Lit but blank | check LCD_CS, LCD_RS, LCD_RST, SDI and SCK |
| Dark | check VCC, GND and LED |

If `invert` or `bgr` fixes it, change `inverted` or `bgr` at the top of the class in `ST7796.h` to keep it.

## License and credits
GPL-3.0, see `LICENSE` in the main project folder.

Fonts made from Liberation Sans, SIL Open Font License (`FONT-LICENSE.txt`). Display startup values as in TFT_eSPI by Bodmer.
