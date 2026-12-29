// ChordView.h - draws the 296 x 128 screen on any Adafruit_GFX surface.
#pragma once
#include <Adafruit_GFX.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include "ChordEngine.h"

namespace view {

static const int W = 296, H = 128;
static const int KB_TOP = 65;   // keyboard fills y = KB_TOP .. H-1

inline bool isBlack(int m) { int p = m % 12; return p == 1 || p == 3 || p == 6 || p == 8 || p == 10; }

inline int textWidth(Adafruit_GFX &g, const char *s) {
  int16_t x, y; uint16_t w, h;
  g.getTextBounds(s, 0, 40, &x, &y, &w, &h);
  return x + w;
}
inline void text(Adafruit_GFX &g, int x, int y, const char *s) { g.setCursor(x, y); g.print(s); }
inline void textRight(Adafruit_GFX &g, int y, const char *s) { text(g, W - 4 - textWidth(g, s), y, s); }

// Held white keys turn black at the front and carry their letter; held black keys
// turn white with a dot. A small hollow ring marks the
// other places where the same chord tones live.
inline void keyboard(Adafruit_GFX &g, const chord::Notes &n, bool flats, uint16_t ink, uint16_t paper) {
  const char *const *NAMES = flats ? chord::FLAT : chord::SHARP;
  int lo = n.low(), hi = n.high();
  int first, last;
  if (lo < 0) { first = 48; last = 71; }            // C3-B4 at rest
  else {
    first = lo / 12 * 12;
    int oct = hi / 12 - lo / 12 + 1;
    if (oct < 2) oct = 2;
    last = first + oct * 12 - 1;
    if (oct > 4) { first = 21; last = 108; if (lo < 21) first = 0; if (hi > 108) last = 127; }
  }
  int whites = 0;
  for (int m = first; m <= last; m++) whites += !isBlack(m);
  const int w = (W - 1) / whites;
  const int x0 = (W - (w * whites + 1)) / 2;
  const int kh = H - KB_TOP, bh = kh * 58 / 100;
  const int bw = w * 62 / 100 | 1;
  const bool letters = w >= 18;
  const uint16_t tones = n.pcs();
  const int ring = w >= 18 ? 3 : w >= 10 ? 2 : 0;

  int x = x0;
  for (int m = first; m <= last; m++) {
    if (isBlack(m)) continue;
    g.drawRect(x, KB_TOP, w + 1, kh, ink);
    int cx = x + w / 2;
    if (n.on[m]) {
      g.fillRect(x, KB_TOP + bh + 3, w + 1, kh - bh - 3, ink);  // the wide front part of the key
      if (letters) {
        g.setFont(&FreeSansBold9pt7b);
        g.setTextColor(paper);
        int16_t bx, by; uint16_t tw, th;
        g.getTextBounds(NAMES[m % 12], 0, 0, &bx, &by, &tw, &th);
        text(g, cx - tw / 2 - bx + 1, H - 7, NAMES[m % 12]);
        g.setTextColor(ink);
      }
    } else if (ring && (tones >> (m % 12) & 1)) {
      g.drawCircle(cx, H - 10, ring, ink);
    }
    x += w;
  }
  int wi = 0;
  for (int m = first; m <= last; m++) {
    if (!isBlack(m)) { wi++; continue; }
    int bx = x0 + wi * w - bw / 2;
    if (n.on[m]) {
      g.fillRect(bx - 2, KB_TOP, bw + 4, bh + 2, paper);
      g.drawFastHLine(bx - 2, KB_TOP, bw + 4, ink);
      g.drawRect(bx, KB_TOP, bw, bh, ink);
      if (w >= 10) {
        int r = bw / 2 - 2;
        if (r >= 3) g.fillCircle(bx + bw / 2, KB_TOP + bh - r - 4, r, ink);
        else g.fillRect(bx + 2, KB_TOP + bh - 12, bw - 4, 10, ink);
      } else {
        g.drawFastVLine(bx + bw / 2, KB_TOP + bh / 2, bh / 2 - 1, ink);
      }
    } else {
      g.fillRect(bx - 1, KB_TOP + 1, bw + 2, bh + 1, paper);  // halo, so it stays visible on a held key
      g.fillRect(bx, KB_TOP, bw, bh, ink);
      if (ring && (tones >> (m % 12) & 1)) g.drawCircle(bx + bw / 2, KB_TOP + bh - 7, ring, paper);
    }
  }
}

inline void draw(Adafruit_GFX &g, const chord::Notes &n, bool flats, uint16_t ink, uint16_t paper) {
  const chord::Result r = chord::detect(n, flats);
  g.setTextWrap(false);
  g.setTextColor(ink);

  // Right column: quality and inversion
  g.setFont(&FreeSans9pt7b);
  int right = 0;
  if (r.quality[0]) {
    textRight(g, 14, r.quality);
    textRight(g, 34, r.position);
    int a = textWidth(g, r.quality), b = textWidth(g, r.position);
    right = (a > b ? a : b) + 10;
  }

  // Chord name: the largest size that fits beside it
  if (r.named) {
    const GFXfont *sizes[] = {&FreeSansBold24pt7b, &FreeSansBold18pt7b, &FreeSansBold12pt7b, &FreeSansBold9pt7b};
    for (const GFXfont *f : sizes) {
      g.setFont(f);
      if (textWidth(g, r.main) <= W - 4 - right) break;
    }
    text(g, 1, 34, r.main);
  } else {
    g.setFont(&FreeSansBold12pt7b);
    text(g, 1, 28, r.any ? r.alt : "Play some notes");
  }

  // Second row: the notes actually held, then alternatives if there is room
  if (r.any) {
    const char *const *NAMES = flats ? chord::FLAT : chord::SHARP;
    g.setFont(&FreeSansBold9pt7b);
    int x = 1;
    for (int m = 0; m < 128; m++) {
      if (!n.on[m]) continue;
      char s[8];
      snprintf(s, sizeof s, "%s%d", NAMES[m % 12], m / 12 - 1);
      int tw = textWidth(g, s);
      if (x + tw > W - 16) { text(g, x, 60, "..."); x = W; break; }
      text(g, x, 60, s);
      x += tw + 8;
    }
    g.setFont(&FreeSans9pt7b);
    if (r.named && r.alt[0] && x + textWidth(g, r.alt) + 6 <= W) textRight(g, 60, r.alt);
  }
  keyboard(g, n, flats, ink, paper);
}

}  // namespace view
