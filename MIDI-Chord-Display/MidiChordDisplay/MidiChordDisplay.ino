// MIDI Chord Display - shows the chord you play over MIDI on e-paper
// Board:   Seeed XIAO RP2040  (core: "Raspberry Pi Pico/RP2040" by Earle Philhower)
// Display: Waveshare 2.9" e-Paper Module, 296 x 128, black/white
// Library: GxEPD2 (Library Manager; also installs Adafruit GFX)
//
// MIDI in, both always active:
//   USB       the XIAO appears on the computer as a MIDI device, "Chord Display"
//   5-pin DIN through a 6N139 optocoupler into D7
// Leave Tools > USB Stack on "Pico SDK".
//
// Shows Cmaj7 at power-up. For testing without MIDI, type in the Serial Monitor
// (115200, newline):
//   C4 E4 G4 Bb4     or   60 64 67 70     show any notes
//   demo                                  step through a few chords
//   sharp / flat / clear
//   contrast 0 ... contrast 3            full redraws: higher = darker, slower (V1 panel)
//   speed 0 ... speed 3                  chord changes: higher = faster, paler (V1 panel)
//   clean 0 ... clean 2                  ghost removal: off, when you pause, every chord (V1 panel)

// ---- Set this to match the back of your display -------------------------
#define PANEL_VERSION 1   // 1 = no "V2" label on the back,  2 = "V2" label
#define CONTRAST 3        // 0 to 3, for the clean redraw when you pause
#define SPEED 2           // 0 to 3, for chord changes while you play. Try "speed 3" live
#define CLEAN 0           // ghost removal: 0 = off, 1 = short blink when you hold or pause, 2 = every chord
// --------------------------------------------------------------------------

#include <GxEPD2_BW.h>
#include <MIDIUSB.h>       // comes with the RP2040 core
#include "ChordEngine.h"
#include "ChordView.h"
#include "MidiInput.h"

// SCK = D8 and MOSI = D10 are the board's SPI pins. D4-D7 stay free (D7 = MIDI in later).
static const int PIN_BUSY = D0, PIN_CS = D1, PIN_DC = D2, PIN_RST = D3;

#if PANEL_VERSION == 1
#include "PanelV1.h"
typedef PanelV1 Panel;             // IL3820 controller
#else
typedef GxEPD2_290_T94_V2 Panel;   // SSD1680 controller
#endif
GxEPD2_BW<Panel, Panel::HEIGHT> display(Panel(PIN_CS, PIN_DC, PIN_RST, PIN_BUSY));

static const int MIN_NOTES = 2;              // ignore single notes, to spare the panel (1 = show them)
static const uint32_t SETTLE_MS = 60;        // let all the fingers land before drawing
static const uint32_t RELEASE_MS = 200;      // longer after a release, so lifting a chord draws nothing
static const uint32_t DYAD_MS = 250;         // two notes may be half a chord: wait a little longer
static const uint32_t REST_MS = 5000;        // quiet time before switching the panel's voltages off
static const uint32_t WIPE_MS = 1000;        // quiet time before the short blink that removes ghosts
static const int WIPE_AFTER = 4;             // while playing non-stop, blink after this many quick changes
static const uint32_t CLEAN_MS = 15000;      // quiet time before a clean, dark full redraw
static const uint32_t SLEEP_MS = 60000;      // quiet time before deep sleep
static const int CLEAN_FORCED = 40;          // full redraw at once after this many quick ones

enum Mode { QUICK, WIPE, FULL };  // kinds of redraw; must stay above the first function

midi::State keys;               // live MIDI
midi::Parser dinParser;
chord::Notes held, shown;       // what should be on screen, what is
bool flats = false, shownFlats = false;
uint32_t changedAt = 0, drawnAt = 0, settle = SETTLE_MS;
int partials = 0;               // since the last full redraw
int ghosts = 0;                 // quick changes since the last wipe
uint8_t cleanMode = CLEAN;
int demoStep = -1;
bool pending = false;           // MIDI notes changed, not yet on screen
bool resting = false, asleep = false, needFull = true;

// Called from loop() and also while the panel is refreshing, so no note is missed.
void readMidi() {
  const int before = keys.held.count();
  while (Serial1.available()) dinParser.feed(Serial1.read(), keys);
  uint8_t p[4];
  while (MidiUSB.readPacket(p)) {
    const uint8_t cin = p[0] & 0x0F;       // 8 = note off, 9 = note on, B = control change
    if (cin == 0x8 || cin == 0x9 || cin == 0xB) keys.message(p[1], p[2], p[3]);
  }
  if (keys.changed) {
    keys.changed = false;
    pending = true;
    changedAt = millis();
    const int count = keys.held.count();
    settle = count < before ? RELEASE_MS : count < 3 ? DYAD_MS : SETTLE_MS;
  }
}
void whileBusy(const void *) { readMidi(); delay(1); }

// Once the notes have settled, hand them to the display. The last chord stays on
// screen when you let go.
void acceptMidi() {
  if (!pending || millis() - changedAt < settle) return;
  pending = false;
  if (keys.held.count() >= MIN_NOTES) { held = keys.held; demoStep = -1; }
}

void redraw(Mode mode) {
  uint32_t t = millis();
#if PANEL_VERSION == 1
  PanelV1::wipe = mode == WIPE;
#else
  if (mode == WIPE) mode = FULL;
#endif
  const bool full = mode == FULL;
  if (full) display.setFullWindow();
  else display.setPartialWindow(0, 0, display.width(), display.height());
  shown = held;
  shownFlats = flats;
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    view::draw(display, shown, shownFlats, GxEPD_BLACK, GxEPD_WHITE);
  } while (display.nextPage());
  partials = full ? 0 : partials + 1;
  ghosts = mode == QUICK ? ghosts + 1 : 0;
  needFull = asleep = false;
  resting = full;            // the library switches the panel off after a full refresh
  drawnAt = millis();

  chord::Result r = chord::detect(shown, shownFlats);
  Serial.printf("%s  %s  %s  (%s refresh, %lu ms)\n", r.named ? r.main : "-", r.position, r.alt,
                mode == FULL ? "full" : mode == WIPE ? "wipe" : "quick", (unsigned long)(drawnAt - t));
}

void setNotes(std::initializer_list<int> notes) {
  held.clear();
  for (int m : notes) held.on[m] = true;
}

// "C4", "F#3", "Bb4" or a plain MIDI number. Returns -1 if it is neither.
int parseNote(const char *s) {
  int m;
  if (isdigit((unsigned char)*s)) m = atoi(s);
  else {
    static const int base[7] = {9, 11, 0, 2, 4, 5, 7};  // A..G
    int c = toupper((unsigned char)*s++);
    if (c < 'A' || c > 'G') return -1;
    m = base[c - 'A'];
    if (*s == '#') { m++; s++; }
    else if (*s == 'b') { m--; s++; }
    if (!isdigit((unsigned char)*s)) return -1;
    m += 12 * (atoi(s) + 1);
  }
  return m >= 0 && m < 128 ? m : -1;
}

void command(char *line) {
  demoStep = -1;
  if (!strcmp(line, "demo")) { demoStep = 0; return; }
  if (!strcmp(line, "clear")) { setNotes({}); return; }
  if (!strcmp(line, "flat") || !strcmp(line, "sharp")) { flats = line[0] == 'f'; return; }
  if (!strncmp(line, "contrast ", 9)) {
#if PANEL_VERSION == 1
    PanelV1::contrast = constrain(atoi(line + 9), 0, 3);
    Serial.printf("Contrast %d\n", PanelV1::contrast);
    needFull = true;
#else
    Serial.println("Contrast is only adjustable on the V1 panel");
#endif
    return;
  }
  if (!strncmp(line, "speed ", 6)) {
#if PANEL_VERSION == 1
    PanelV1::speed = constrain(atoi(line + 6), 0, 3);
    Serial.printf("Speed %d\n", PanelV1::speed);
#else
    Serial.println("Speed is only adjustable on the V1 panel");
#endif
    return;
  }
  if (!strncmp(line, "clean ", 6)) {
#if PANEL_VERSION == 1
    cleanMode = constrain(atoi(line + 6), 0, 2);
    Serial.printf("Clean %d\n", cleanMode);
#else
    Serial.println("Clean is only adjustable on the V1 panel");
#endif
    return;
  }
  chord::Notes n;
  for (char *t = strtok(line, " ,"); t; t = strtok(nullptr, " ,")) {
    int m = parseNote(t);
    if (m < 0) { Serial.printf("Not a note: %s\n", t); return; }
    n.on[m] = true;
  }
  if (n.count()) held = n;
}

void readSerial() {
  static char buf[96];
  static size_t len = 0;
  static uint32_t typedAt = 0;
  static bool greeted = false;
  if (!Serial) greeted = false;
  else if (!greeted) {
    greeted = true;
    Serial.println("Chord Display ready. Type notes (C4 E4 G4 Bb4), demo, contrast 0-3, speed 0-3, clean 0-2");
  }
  // Works with any line-ending setting: a pause also ends the line
  if (len && millis() - typedAt > 300) { buf[len] = 0; len = 0; command(buf); }
  while (Serial.available()) {
    char c = Serial.read();
    typedAt = millis();
    if (c == '\n' || c == '\r') { buf[len] = 0; if (len) command(buf); len = 0; }
    else if (len < sizeof buf - 1) buf[len++] = c;
  }
}

void runDemo() {  // ii-V-I in C with smooth voice leading, then inversions
  if (demoStep < 0 || millis() - drawnAt < 4000) return;
  switch (demoStep++) {
    case 0: setNotes({50, 60, 65, 69}); break;       // Dm7
    case 1: setNotes({43, 59, 65, 69, 62}); break;   // G9
    case 2: setNotes({48, 59, 64, 67}); break;       // Cmaj7
    case 3: setNotes({52, 60, 67}); break;           // C/E
    case 4: setNotes({54, 58, 61, 64}); break;       // F#7
    default: demoStep = -1;
  }
}

void setup() {
  Serial.begin(115200);
  Serial1.setFIFOSize(256);  // DIN MIDI on D7
  Serial1.begin(31250);
  MidiUSB.setName("Chord Display");
  MidiUSB.begin();
  display.epd2.setBusyCallback(whileBusy);
#if PANEL_VERSION == 1
  PanelV1::contrast = CONTRAST;
  PanelV1::speed = SPEED;
#else
  cleanMode = 0;             // V2: ghosts are removed by the full redraw at rest
#endif
  display.init(0);           // "Busy Timeout!" in the monitor means wiring or PANEL_VERSION
  display.setRotation(1);    // landscape; use 3 to turn it upside down
  setNotes({60, 64, 67, 71});  // Cmaj7
}

void loop() {
  readSerial();
  runDemo();
  readMidi();
  acceptMidi();
  uint32_t now = millis();

  if (needFull || !(held == shown) || flats != shownFlats) {
    const bool wipe = cleanMode == 2 || (cleanMode == 1 && ghosts >= WIPE_AFTER);
    redraw(needFull || partials >= CLEAN_FORCED ? FULL : wipe ? WIPE : QUICK);
    return;
  }
  if (cleanMode && ghosts && !pending && now - drawnAt > WIPE_MS) {
    redraw(WIPE);
    return;
  }
  // E-paper must not be left powered. The slow clean redraw waits for a real pause,
  // because a chord played during it has to wait for it to finish.
  if (!resting && now - drawnAt > REST_MS) {
    display.powerOff();
    resting = true;
  }
  if (partials && now - drawnAt > CLEAN_MS) {
    redraw(FULL);
    return;
  }
  if (!asleep && now - drawnAt > SLEEP_MS) {
    display.hibernate();
    asleep = true;
  }
}
