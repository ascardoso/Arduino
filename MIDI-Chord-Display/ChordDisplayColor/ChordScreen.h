// ChordScreen.h - draws the dark 480 x 320 chord screen into memory. Plain C++, no Arduino.
#pragma once
#include "ChordEngine.h"
#include "Fonts.h"

namespace screen {

static const int W = 480, H = 320;
static const int KB_TOP = 168, KB_X = 2;

// ---- Colors: change them here (0xRRGGBB) ----
enum Color : uint8_t { BG, INK, SOFT, WHITEKEY, BLACKKEY, ROOT, THIRD, FIFTH, SEVENTH, EXTRA, COLORS };
static const uint32_t RGB[COLORS] = {
  0x07090C,  // background, and the letters on colored keys
  0xFFFFFF,  // chord name
  0xAEB7C2,  // small text
  0xDDE2E7,  // white keys
  0x12161B,  // black keys
  0xFF9A2E,  // root
  0x58B7FF,  // 3rd (also 2nd and 4th in sus chords)
  0x6BE3B4,  // 5th
  0xCFA3FF,  // 7th and 6th
  0xFF8FB0,  // 9th, 11th, 13th
};

// One byte per pixel: 16 steps from BG to a color, so that edges are smooth.
static uint8_t pixels[H][W];
static uint16_t palette[COLORS * 16];   // RGB565

inline void buildPalette() {
  for (int c = 0; c < COLORS; c++)
    for (int a = 0; a < 16; a++) {
      int v[3];
      for (int k = 0; k < 3; k++) {
        const int s = 16 - 8 * k, from = RGB[BG] >> s & 255, to = RGB[c] >> s & 255;
        v[k] = from + (to - from) * a / 15;
      }
      palette[c * 16 + a] = (v[0] >> 3) << 11 | (v[1] >> 2) << 5 | v[2] >> 3;
    }
}

inline void fill(int x, int y, int w, int h, Color c) {
  for (int j = y < 0 ? 0 : y; j < y + h && j < H; j++)
    for (int i = x < 0 ? 0 : x; i < x + w && i < W; i++) pixels[j][i] = c * 16 + 15;
}

inline int width(const Font &f, const char *s) {
  int w = 0;
  for (; *s; s++) if (*s >= 32 && *s < 127) w += f.glyph[*s - 32].adv;
  return w;
}

// Text in color c on the background, or dark text on a field of color c (cut = true).
inline int text(const Font &f, int x, int base, const char *s, Color c, bool cut = false) {
  for (; *s; s++) {
    if (*s < 32 || *s > 126) continue;
    const Glyph &g = f.glyph[*s - 32];
    const uint8_t *p = f.bits + g.at;
    for (int j = 0, n = 0; j < g.h; j++)
      for (int i = 0; i < g.w; i++, n++) {
        const int a = n & 1 ? p[n >> 1] & 15 : p[n >> 1] >> 4;
        const int px = x + g.dx + i, py = base - g.dy + j;
        if (a && px >= 0 && px < W && py >= 0 && py < H) pixels[py][px] = c * 16 + (cut ? 15 - a : a);
      }
    x += g.adv;
  }
  return x;
}
inline void textRight(const Font &f, int base, const char *s, Color c) { text(f, W - 14 - width(f, s), base, s, c); }

inline bool isBlack(int m) { return 0x54A >> (m % 12) & 1; }

// What a note does in the chord, from its distance above the root.
struct Role { const char *label; Color color; };
inline Role roleOf(int note, const chord::Result &r) {
  if (r.root < 0) return {"", THIRD};
  const uint16_t m = r.mask;
  auto has = [m](int i) { return m >> i & 1; };
  const bool third = has(3) || has(4), seventh = has(10) || has(11);
  switch ((note - r.root + 120) % 12) {
    case 0:  return {"root", ROOT};
    case 1:  return {"b9", EXTRA};
    case 2:  return third || seventh ? Role{"9th", EXTRA} : Role{"2nd", THIRD};
    case 3:  return has(4) ? Role{"#9", EXTRA} : Role{"3rd", THIRD};
    case 4:  return {"3rd", THIRD};
    case 5:  return third ? Role{"11th", EXTRA} : Role{"4th", THIRD};
    case 6:  return has(7) ? Role{"#11", EXTRA} : Role{"b5", FIFTH};
    case 7:  return {"5th", FIFTH};
    case 8:  return has(7) ? Role{"b13", EXTRA} : Role{"#5", FIFTH};
    case 9:  return has(6) && !has(7) ? Role{"7th", SEVENTH}      // diminished 7th
                  : seventh ? Role{"13th", EXTRA} : Role{"6th", SEVENTH};
    default: return {"7th", SEVENTH};
  }
}

// The keyboard always shows two octaves, so the keys stay large. This picks the two
// that hold the most notes; when tied, the higher ones, so a low bass note is left out first.
inline int firstKey(const chord::Notes &n) {
  int best = 48, most = 0;                          // C3-B4 at rest
  for (int c = 0; c + 23 < 128; c += 12) {
    int k = 0;
    for (int m = c; m < c + 24; m++) k += n.on[m];
    if (k && k >= most) { most = k; best = c; }
  }
  // Keep a narrow chord in the lower octave, with free keys above it
  if (best >= 12) {
    int k = 0;
    for (int m = best - 12; m < best + 12; m++) k += n.on[m];
    if (k == most && n.high() >= best + 12) return best;
  }
  int lowIn = best;
  while (lowIn < best + 23 && !n.on[lowIn]) lowIn++;
  if (most && lowIn >= best + 12 && best + 35 < 128) best += 12;
  return best;
}

// A thin map of all 88 keys above the keyboard: the brighter part is what the keyboard
// shows, and every held note has a colored mark, also those outside it.
inline void overview(const chord::Notes &n, const chord::Result &r) {
  const int y = 151, h = 9, first = firstKey(n);
  auto xOf = [](int m) { m = m < 21 ? 21 : m > 109 ? 109 : m; return KB_X + (m - 21) * (W - 2 * KB_X) / 88; };
  for (int j = y; j < y + h; j++)
    for (int x = KB_X; x < W - KB_X; x++)
      pixels[j][x] = SOFT * 16 + (x >= xOf(first) && x < xOf(first + 24) ? 8 : 3);
  for (int m = 0; m < 128; m++)
    if (n.on[m]) { const int x = xOf(m > 108 ? 108 : m); fill(x - 1, y - 2, 7, h + 4, BG); fill(x, y - 2, 5, h + 4, roleOf(m, r).color); }
}

inline void keyboard(const chord::Notes &n, const chord::Result &r, bool flats) {
  const char *const *NAMES = flats ? chord::FLAT : chord::SHARP;
  const int first = firstKey(n), last = first + 23;
  int whites = 0;
  for (int m = first; m <= last; m++) whites += !isBlack(m);
  const int w = (W - 2 * KB_X) / whites, x0 = (W - w * whites) / 2;
  const int bw = w * 7 / 10, bh = 92;

  int x = x0;
  for (int m = first; m <= last; m++) {
    if (isBlack(m)) continue;
    const Color c = n.on[m] ? roleOf(m, r).color : WHITEKEY;
    fill(x, KB_TOP, w - 1, H - KB_TOP, c);
    if (n.on[m] && w >= 14) {
      const Font &f = w >= 28 ? Bold22 : Bold15;
      text(f, x + (w - 1 - width(f, NAMES[m % 12])) / 2, H - 14, NAMES[m % 12], c, true);
    }
    x += w;
  }
  int wi = 0;
  for (int m = first; m <= last; m++) {
    if (!isBlack(m)) { wi++; continue; }
    const int bx = x0 + wi * w - bw / 2 - 1;
    const Color c = n.on[m] ? roleOf(m, r).color : BLACKKEY;
    fill(bx - 1, KB_TOP, bw + 2, bh + 1, BG);
    fill(bx, KB_TOP, bw, bh, c);
    if (n.on[m] && bw >= 22)
      text(Bold15, bx + (bw - width(Bold15, NAMES[m % 12])) / 2, KB_TOP + bh - 9, NAMES[m % 12], c, true);
  }
}

inline void draw(const chord::Notes &n, bool flats) {
  const char *const *NAMES = flats ? chord::FLAT : chord::SHARP;
  const chord::Result r = chord::detect(n, flats);
  memset(pixels, 0, sizeof pixels);

  // Right column: quality and inversion, or the interval between two notes
  const char *top = r.quality[0] ? r.quality : r.named ? r.alt : "";
  int right = width(Text19, top);
  if (width(Text19, r.position) > right) right = width(Text19, r.position);
  textRight(Text19, 42, top, INK);
  textRight(Text19, 70, r.position, SOFT);

  // Chord name: the largest size that fits beside it
  const char *name = r.named ? r.main : r.any ? "No standard chord" : "Play some notes";
  const Font *sizes[] = {&Name84, &Name64, &Name48, &Name34};
  const Font *f = &Name34;
  if (r.named)
    for (const Font *s : sizes) if (width(*s, name) <= W - 28 - (right ? right + 12 : 0)) { f = s; break; }
  text(*f, 12, f == &Name84 ? 84 : f == &Name64 ? 78 : 68, name, INK);

  // The notes held, each with its place in the chord. Drops the labels, then shrinks, if crowded.
  if (r.any) {
    char s[8];
    for (int style = 0; style < 3; style++) {
      const Font &nf = style < 2 ? Bold28 : Bold15;
      const bool roles = style == 0 && r.root >= 0 && r.mask != 1;
      const int gap = style == 0 ? 20 : style == 1 ? 16 : 8;
      int need = 14;
      for (int m = 0; m < 128; m++) if (n.on[m]) {
        snprintf(s, sizeof s, "%s%d", NAMES[m % 12], m / 12 - 1);
        need += width(nf, s) + gap + (roles ? 7 + width(Text17, roleOf(m, r).label) : 0);
      }
      if (need - gap > W - 14 && style < 2) continue;
      int x = 14;
      for (int m = 0; m < 128; m++) if (n.on[m]) {
        snprintf(s, sizeof s, "%s%d", NAMES[m % 12], m / 12 - 1);
        if (x + width(nf, s) > W - 14) { text(nf, x, 139, "...", SOFT); break; }
        const Role role = roleOf(m, r);
        x = text(nf, x, 139, s, role.color);
        if (roles) x = text(Text17, x + 7, 139, role.label, SOFT);
        x += gap;
      }
      if (r.quality[0] && r.alt[0] && x + 10 + width(Text17, r.alt) <= W - 14) textRight(Text17, 139, r.alt, SOFT);
      break;
    }
  }
  overview(n, r);
  keyboard(n, r, flats);
}

}  // namespace screen
