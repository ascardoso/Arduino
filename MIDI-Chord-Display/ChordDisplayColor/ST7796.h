// ST7796.h - small driver for the 3.5" 480 x 320 IPS module (MSP3525 / MSP3526).
// Sends only the parts of the picture that changed. No display library needed.
// The startup values are the usual ones for this chip, as in TFT_eSPI by Bodmer.
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include "ChordScreen.h"

class ST7796 {
 public:
  uint32_t hz = 32000000;
  bool inverted = true;    // IPS panels need this
  bool bgr = true;
  bool flipped = false;    // true = picture turned upside down
  void (*whileSending)() = nullptr;

  ST7796(int cs, int dc, int rst, int led) : _cs(cs), _dc(dc), _rst(rst), _led(led) {}

  void begin() {
    pinMode(_led, OUTPUT); digitalWrite(_led, LOW);     // dark until the first picture is there
    pinMode(_cs, OUTPUT);  digitalWrite(_cs, HIGH);
    pinMode(_dc, OUTPUT);  digitalWrite(_dc, HIGH);
    pinMode(_rst, OUTPUT); digitalWrite(_rst, HIGH);
    SPI.begin();
    delay(20);
    digitalWrite(_rst, LOW); delay(20);
    digitalWrite(_rst, HIGH); delay(150);
    cmd(0x01); delay(150);                              // reset
    cmd(0x11); delay(120);                              // wake up
    cmd(0xF0, {0xC3}); cmd(0xF0, {0x96});               // unlock the settings below
    cmd(0x3A, {0x55});                                  // 16-bit color
    cmd(0xB4, {0x01});
    cmd(0xB6, {0x80, 0x02, 0x3B});
    cmd(0xE8, {0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33});
    cmd(0xC1, {0x06}); cmd(0xC2, {0xA7}); cmd(0xC5, {0x18});
    delay(120);
    cmd(0xE0, {0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F, 0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B});
    cmd(0xE1, {0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B, 0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B});
    delay(120);
    cmd(0xF0, {0x3C}); cmd(0xF0, {0x69});               // lock again
    applyLook();
    cmd(0x29);                                          // display on
  }

  // Call after changing inverted, bgr or flipped.
  void applyLook() {
    cmd(inverted ? 0x21 : 0x20);
    cmd(0x36, {(uint8_t)((flipped ? 0xE0 : 0x20) | (bgr ? 0x08 : 0))});
    _all = true;
  }

  void light(int percent) { analogWrite(_led, constrain(percent, 0, 100) * 255 / 100); }

  void show() {
    int y0 = 0, a0 = 0, b0 = -1;                        // rows y0.. share the changed span a0..b0
    for (int y = 0; y <= screen::H; y++) {
      int a = 0, b = -1;
      if (y < screen::H)
        for (int t = 0; t < TILES; t++) {
          uint32_t h = 2166136261u;
          for (int i = 0; i < TILE; i++) h = (h ^ screen::pixels[y][t * TILE + i]) * 16777619u;
          if (_all || h != _seen[y][t]) { if (b < 0) a = t; b = t; }
          _seen[y][t] = h;
        }
      if (y < screen::H && a == a0 && b == b0) continue;
      if (b0 >= 0) send(a0 * TILE, y0, (b0 - a0 + 1) * TILE, y - y0);
      y0 = y; a0 = a; b0 = b;
    }
    _all = false;
  }

 private:
  static const int TILE = 60, TILES = screen::W / TILE;
  int _cs, _dc, _rst, _led;
  bool _all = true;
  uint32_t _seen[screen::H][TILES] = {};

  void start() { SPI.beginTransaction(SPISettings(hz, MSBFIRST, SPI_MODE0)); digitalWrite(_cs, LOW); }
  void stop() { digitalWrite(_cs, HIGH); SPI.endTransaction(); }
  void put(uint8_t c, const uint8_t *data, size_t n) {
    digitalWrite(_dc, LOW); SPI.transfer(c); digitalWrite(_dc, HIGH);
    if (n) SPI.transfer(data, nullptr, n);
  }
  void cmd(uint8_t c, std::initializer_list<uint8_t> d = {}) { start(); put(c, d.begin(), d.size()); stop(); }

  void send(int x, int y, int w, int h) {
    const int x1 = x + w - 1, y1 = y + h - 1;
    const uint8_t cols[4] = {(uint8_t)(x >> 8), (uint8_t)x, (uint8_t)(x1 >> 8), (uint8_t)x1};
    const uint8_t rows[4] = {(uint8_t)(y >> 8), (uint8_t)y, (uint8_t)(y1 >> 8), (uint8_t)y1};
    static uint8_t line[screen::W * 2];
    start();
    put(0x2A, cols, 4);
    put(0x2B, rows, 4);
    put(0x2C, nullptr, 0);
    for (int j = y; j <= y1; j++) {
      for (int i = 0; i < w; i++) {
        const uint16_t c = screen::palette[screen::pixels[j][x + i]];
        line[i * 2] = c >> 8; line[i * 2 + 1] = c;
      }
      SPI.transfer(line, nullptr, w * 2);
      if (whileSending) whileSending();                 // keep listening to MIDI
    }
    stop();
  }
};
