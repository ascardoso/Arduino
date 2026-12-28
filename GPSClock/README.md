# GPS Clock

A 24-hour clock for the Arduino Nano. It gets the time from a GPS module and shows it in large digits on a 2.9" e-paper display.

- Pacific time, with US daylight saving handled automatically
- Partial refresh every minute, full refresh every 10 minutes to clear ghosting
- Keeps running if the GPS signal drops, then shows `--:--` after 30 minutes without it

## Hardware

- Arduino Nano (ATmega328P)
- Waveshare 2.9" e-paper display, V1, black/white, 296 x 128
- GPS module with serial output at 9600 baud

## Wiring

| Part | Pin | Nano |
|---|---|---|
| GPS | TX | D3 |
| GPS | RX | D2 |
| Display | BUSY | D7 |
| Display | RST | D8 |
| Display | DC | D9 |
| Display | CS | D10 |
| Display | DIN | D11 |
| Display | CLK | D13 |

Power and ground are not listed. Check the voltage each module needs.

## Libraries

Install these from the Arduino IDE's Library Manager, and accept the extra libraries it asks for:

- GxEPD2
- TinyGPSPlus

## Upload

1. Open `GPSClock.ino` in the Arduino IDE.
2. Choose **Arduino Nano** as the board, then select its port.
3. Under **Tools > Processor**, choose **ATmega328P (Old Bootloader)** or **ATmega328P**. If one fails to upload, try the other.
4. Upload.

The display shows `--:--` until the GPS has the time. This can take a few minutes and is fastest near a window.

## Settings

These are near the top of the sketch:

| Setting | Default | What it does |
|---|---|---|
| `FULL_REFRESH_MINUTES` | 10 | Partial refreshes before a full one. Lower it if you see ghosting. |
| `STALE_MS` | 30 minutes | How long to keep showing the time without GPS |
| `GPS_BAUD` | 9600 | GPS module speed |
| `TIME_X`, `TIME_Y` | 26, 103 | Position of the time on the screen |

The time zone rules are in `utcToPacific()`.

## Troubleshooting

Open the Serial Monitor at 9600 baud. The sketch prints its GPS status every 10 seconds.

- **`No data from GPS`**: check the wiring and baud rate. If TX and RX are reversed, swap the values of `NANO_RX_PIN` and `NANO_TX_PIN`.
- **`waiting for time`**: the GPS is connected but doesn't have the time yet. Move it near a window.
- **Blank or garbled display**: check the wiring and the panel version. For a V2 panel, change `GxEPD2_290` to `GxEPD2_290_T94_V2` in all three places.

## Original clock

The source code of the first version was lost. `nano-backup.hex` is a copy of its compiled program, read from the Nano before this sketch replaced it. The digits in this sketch (Logisoso, 78 pixels tall) were recovered from that file.
