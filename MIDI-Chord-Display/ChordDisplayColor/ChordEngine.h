// ChordEngine.h - port of detect() from VisualKeyboard/MIDI_Chord_Keyboard_88.html
// Same templates, same order, same scoring. Plain C++, no Arduino dependencies.
// Accidentals are ASCII here ('#', 'b') because the display fonts are ASCII only.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace chord {

struct Template {
  const char *suffix;
  uint16_t mask;        // bit n set = interval of n semitones above the root
  const char *quality;  // long name for the display (not in the browser version)
  bool tertian;         // true if 1st/2nd/3rd inversion are meaningful names
};

constexpr uint16_t iv() { return 0; }
template <typename... T> constexpr uint16_t iv(int a, T... rest) {
  return (uint16_t)((1u << a) | iv(rest...));
}

// Earlier = preferred, exactly as in TPL[] in the browser version.
static const Template TPL[] = {
  {"",         iv(0,4,7),          "Major",             true},
  {"m",        iv(0,3,7),          "Minor",             true},
  {"7",        iv(0,4,7,10),       "Dominant 7th",      true},
  {"maj7",     iv(0,4,7,11),       "Major 7th",         true},
  {"m7",       iv(0,3,7,10),       "Minor 7th",         true},
  {"dim",      iv(0,3,6),          "Diminished",        true},
  {"aug",      iv(0,4,8),          "Augmented",         true},
  {"sus4",     iv(0,5,7),          "Suspended 4th",     false},
  {"sus2",     iv(0,2,7),          "Suspended 2nd",     false},
  {"6",        iv(0,4,7,9),        "Major 6th",         false},
  {"m6",       iv(0,3,7,9),        "Minor 6th",         false},
  {"m7b5",     iv(0,3,6,10),       "Half-diminished",   true},
  {"dim7",     iv(0,3,6,9),        "Diminished 7th",    true},
  {"mMaj7",    iv(0,3,7,11),       "Minor-major 7th",   true},
  {"add9",     iv(0,2,4,7),        "Major add 9",       false},
  {"madd9",    iv(0,2,3,7),        "Minor add 9",       false},
  {"add11",    iv(0,4,5,7),        "Major add 11",      false},
  {"9",        iv(0,2,4,7,10),     "Dominant 9th",      false},
  {"maj9",     iv(0,2,4,7,11),     "Major 9th",         false},
  {"m9",       iv(0,2,3,7,10),     "Minor 9th",         false},
  {"7sus4",    iv(0,5,7,10),       "7th suspended 4th", false},
  {"7b9",      iv(0,1,4,7,10),     "Dominant 7 b9",     false},
  {"7#9",      iv(0,3,4,7,10),     "Dominant 7 #9",     false},
  {"7b5",      iv(0,4,6,10),       "Dominant 7 b5",     true},
  {"aug7",     iv(0,4,8,10),       "Augmented 7th",     true},
  {"7#11",     iv(0,4,6,7,10),     "Dominant 7 #11",    false},
  {"7b13",     iv(0,4,7,8,10),     "Dominant 7 b13",    false},
  {"9sus4",    iv(0,2,5,7,10),     "9th suspended 4th", false},
  {"6/9",      iv(0,2,4,7,9),      "Major 6/9",         false},
  {"m6/9",     iv(0,2,3,7,9),      "Minor 6/9",         false},
  {"maj7#11",  iv(0,4,6,7,11),     "Major 7 #11",       false},
  {"11",       iv(0,2,4,5,7,10),   "Dominant 11th",     false},
  {"m11",      iv(0,2,3,5,7,10),   "Minor 11th",        false},
  {"13",       iv(0,2,4,7,9,10),   "Dominant 13th",     false},
  {"maj13",    iv(0,2,4,7,9,11),   "Major 13th",        false},
  {"5",        iv(0,7),            "Power chord",       false},
  {"7(no5)",   iv(0,4,10),         "Dominant 7, no 5th", false},
  {"m7(no5)",  iv(0,3,10),         "Minor 7, no 5th",   false},
  {"maj7(no5)",iv(0,4,11),         "Major 7, no 5th",   false},
};
static const int TPL_COUNT = sizeof(TPL) / sizeof(TPL[0]);

static const char *const SHARP[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static const char *const FLAT[12]  = {"C","Db","D","Eb","E","F","Gb","G","Ab","A","Bb","B"};
static const char *const INTV[12]  = {"unison","minor 2nd","major 2nd","minor 3rd","major 3rd",
  "perfect 4th","tritone","perfect 5th","minor 6th","major 6th","minor 7th","major 7th"};

struct Result {
  bool any = false;      // at least one note held
  bool named = false;    // main holds a name
  char main[24] = "";    // "Cmaj7", "C/E", "C + E"
  char alt[64] = "";     // "also: ...", interval name, "single note", ...
  char quality[24] = ""; // "Major 7th"
  char position[24] = "";// "Root position", "1st inversion", "Bass: D"
  int root = -1;         // pitch class of the root, or -1 if there is no named chord
  uint16_t mask = 0;     // the chord's intervals above the root
};

struct Notes {           // which MIDI notes are held
  bool on[128] = {};
  void clear() { memset(on, 0, sizeof on); }
  int low() const  { for (int i = 0; i < 128; i++) if (on[i]) return i; return -1; }
  int high() const { for (int i = 127; i >= 0; i--) if (on[i]) return i; return -1; }
  int count() const { int c = 0; for (bool b : on) c += b; return c; }
  uint16_t pcs() const { uint16_t m = 0; for (int i = 0; i < 128; i++) if (on[i]) m |= 1u << (i % 12); return m; }
  bool operator==(const Notes &o) const { return !memcmp(on, o.on, sizeof on); }
};

inline Result detect(const Notes &n, bool flats) {
  const char *const *NAMES = flats ? FLAT : SHARP;
  Result r;
  int lo = n.low(), hi = n.high();
  if (lo < 0) return r;
  r.any = true;
  const int bass = lo % 12;

  // Distinct pitch classes in order of first appearance from the bass up
  int pcs[12], np = 0;
  uint16_t seen = 0;
  for (int i = lo; i <= hi; i++) {
    int p = i % 12;
    if (n.on[i] && !(seen & (1u << p))) { seen |= 1u << p; pcs[np++] = p; }
  }
  if (np == 1) {
    r.named = true;
    r.root = bass;
    r.mask = 1;
    snprintf(r.main, sizeof r.main, "%s", NAMES[bass]);
    snprintf(r.alt, sizeof r.alt, "%s", n.count() > 1 ? "octave" : "single note");
    return r;
  }

  // Each root matches at most one template, so 12 slots are enough.
  // Insertion sort on score is stable, like Array.prototype.sort in the browser.
  struct Hit { int root, tpl, score; } hit[12];
  int nh = 0;
  for (int k = 0; k < np; k++) {
    int root = pcs[k];
    uint16_t rel = (uint16_t)(((seen >> root) | (seen << (12 - root))) & 0x0FFF);
    for (int t = 0; t < TPL_COUNT; t++) {
      if (TPL[t].mask != rel) continue;
      Hit h = {root, t, (root == bass ? 0 : 100) + t};
      int j = nh++;
      while (j > 0 && hit[j - 1].score > h.score) { hit[j] = hit[j - 1]; j--; }
      hit[j] = h;
    }
  }

  auto name = [&](const Hit &h, char *out, size_t len) {
    if (h.root == bass) snprintf(out, len, "%s%s", NAMES[h.root], TPL[h.tpl].suffix);
    else snprintf(out, len, "%s%s/%s", NAMES[h.root], TPL[h.tpl].suffix, NAMES[bass]);
  };

  if (nh) {
    r.named = true;
    name(hit[0], r.main, sizeof r.main);
    size_t used = 0;
    for (int k = 1; k < nh && k <= 3; k++) {
      char a[24];
      name(hit[k], a, sizeof a);
      used += snprintf(r.alt + used, sizeof r.alt - used, "%s%s", k == 1 ? "also: " : ", ", a);
      if (used >= sizeof r.alt) break;
    }
    const Template &t = TPL[hit[0].tpl];
    r.root = hit[0].root;
    r.mask = t.mask;
    snprintf(r.quality, sizeof r.quality, "%s", t.quality);
    int b = (bass - hit[0].root + 12) % 12;
    if (b == 0)          snprintf(r.position, sizeof r.position, "Root position");
    else if (!t.tertian) snprintf(r.position, sizeof r.position, "Bass: %s", NAMES[bass]);
    else snprintf(r.position, sizeof r.position, "%s inversion", b <= 4 ? "1st" : b <= 8 ? "2nd" : "3rd");
    return r;
  }
  if (np == 2) {
    r.named = true;
    snprintf(r.main, sizeof r.main, "%s + %s", NAMES[lo % 12], NAMES[hi % 12]);
    snprintf(r.alt, sizeof r.alt, "%s", INTV[(hi - lo) % 12]);
    return r;
  }
  snprintf(r.alt, sizeof r.alt, "No standard chord found");
  return r;
}

}  // namespace chord
