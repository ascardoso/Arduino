// Chord Display Color - shows the chord you play over MIDI on a 3.5" IPS screen
//
// Board:   Seeed XIAO RP2040 (Earle Philhower "Raspberry Pi Pico/RP2040" core)
// Display: 3.5" 480 x 320 IPS, ST7796, SPI (LCDWiki MSP3525 or MSP3526)
// Library: none to install
//
// MIDI in, both always active: USB ("Chord Display"), and 5-pin DIN through a 6N139 into D7.
// Shows Cmaj7 at power-up. In the Serial Monitor (115200) type "help" for commands.

#include <SPI.h>
#include <MIDIUSB.h>       // comes with the RP2040 core
#include "ChordEngine.h"
#include "MidiInput.h"
#include "ChordScreen.h"
#include "ST7796.h"

#define BRIGHTNESS 80      // backlight, 5 to 100
#define FLATS 0            // 1 = Db, Eb, Gb... instead of C#, D#, F#
#define FLIPPED 0          // 1 = turn the picture upside down
#define SPI_MHZ 32         // lower it (16) if you see stray dots or lines

// Display pin -> XIAO: LCD_CS D1, LCD_RS D2, LCD_RST D3, LED D0, SCK D8, SDI D10, VCC 5V, GND GND
ST7796 lcd(D1, D2, D3, D0);

static const int MIN_NOTES = 1;           // 2 = ignore single notes
static const uint32_t SETTLE_MS = 25;     // let all the fingers land before drawing
static const uint32_t RELEASE_MS = 120;   // longer after a release, so lifting a chord draws nothing

midi::State keys;
midi::Parser dinParser;
chord::Notes held, shown;
bool flats = FLATS, redrawNow = true, pending = false;
uint32_t changedAt = 0, drawnAt = 0, settle = SETTLE_MS;
int demoStep = -1;

// Called from loop() and also while the picture is being sent, so no note is missed.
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
    settle = keys.held.count() < before ? RELEASE_MS : SETTLE_MS;
  }
}

// The last chord stays on screen when you let go.
void acceptMidi() {
  if (!pending || millis() - changedAt < settle) return;
  pending = false;
  if (keys.held.count() >= MIN_NOTES) { held = keys.held; demoStep = -1; }
}

void redraw() {
  const uint32_t t = millis();
  redrawNow = false;
  shown = held;
  screen::draw(shown, flats);
  lcd.show();
  drawnAt = millis();
  const chord::Result r = chord::detect(shown, flats);
  Serial.printf("%s  %s  %s  (%lu ms)\n", r.named ? r.main : "-", r.position, r.alt, (unsigned long)(drawnAt - t));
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
  if (!strcmp(line, "help")) {
    Serial.println("Notes like C4 E4 G4 | demo | clear | flat | sharp | light 5-100 | flip | invert | bgr | mhz 8-62");
    return;
  }
  if (!strcmp(line, "demo")) { demoStep = 0; return; }
  if (!strcmp(line, "clear")) { setNotes({}); return; }
  if (!strcmp(line, "flat") || !strcmp(line, "sharp")) { flats = line[0] == 'f'; redrawNow = true; return; }
  if (!strncmp(line, "light ", 6)) { lcd.light(constrain(atoi(line + 6), 5, 100)); return; }
  if (!strncmp(line, "mhz ", 4)) { lcd.hz = constrain(atoi(line + 4), 8, 62) * 1000000u; lcd.applyLook(); redrawNow = true; return; }
  bool look = true;
  if (!strcmp(line, "flip")) lcd.flipped = !lcd.flipped;
  else if (!strcmp(line, "invert")) lcd.inverted = !lcd.inverted;
  else if (!strcmp(line, "bgr")) lcd.bgr = !lcd.bgr;
  else look = false;
  if (look) {
    lcd.applyLook();
    redrawNow = true;
    Serial.printf("flipped %d, inverted %d, bgr %d\n", lcd.flipped, lcd.inverted, lcd.bgr);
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
  else if (!greeted) { greeted = true; Serial.println("Chord Display Color ready. Type help for commands"); }
  if (len && millis() - typedAt > 300) { buf[len] = 0; len = 0; command(buf); }  // works with any line ending
  while (Serial.available()) {
    char c = Serial.read();
    typedAt = millis();
    if (c == '\n' || c == '\r') { buf[len] = 0; if (len) command(buf); len = 0; }
    else if (len < sizeof buf - 1) buf[len++] = c;
  }
}

void runDemo() {
  if (demoStep < 0 || millis() - drawnAt < 1500) return;
  switch (demoStep++) {
    case 0: setNotes({50, 60, 65, 69}); break;       // Dm7
    case 1: setNotes({43, 59, 65, 69, 62}); break;   // G9
    case 2: setNotes({48, 59, 64, 67}); break;       // Cmaj7
    case 3: setNotes({57, 60, 64, 65}); break;       // Fmaj7/A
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
  screen::buildPalette();
  lcd.hz = SPI_MHZ * 1000000u;
  lcd.flipped = FLIPPED;
  lcd.begin();
  lcd.whileSending = readMidi;
  setNotes({60, 64, 67, 71});  // Cmaj7
  redraw();
  lcd.light(BRIGHTNESS);
}

void loop() {
  readSerial();
  runDemo();
  readMidi();
  acceptMidi();
  if (redrawNow || !(held == shown)) redraw();
}
