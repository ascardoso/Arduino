// MidiInput.h - MIDI bytes in, set of sounding notes out. Plain C++, no Arduino.
// Same rules as handle()/on()/off()/setPedal()/panic() in the browser version.
#pragma once
#include "ChordEngine.h"

namespace midi {

// What is sounding: keys down, plus keys released while the sustain pedal is held.
struct State {
  chord::Notes held, phys;
  bool pedal = false;
  bool changed = false;     // set when held changes; the sketch clears it

  void message(uint8_t status, uint8_t a, uint8_t b) {
    a &= 0x7F; b &= 0x7F;
    switch (status & 0xF0) {              // all channels
      case 0x90: if (b) { noteOn(a); break; }  // velocity 0 is a note-off
      // fall through
      case 0x80: noteOff(a); break;
      case 0xB0:
        if (a == 64) setPedal(b >= 64);
        else if (a == 120 || a == 123) panic();
        break;
    }
  }
  void noteOn(int m) { phys.on[m] = true; if (!held.on[m]) { held.on[m] = true; changed = true; } }
  void noteOff(int m) { phys.on[m] = false; if (!pedal && held.on[m]) { held.on[m] = false; changed = true; } }
  void setPedal(bool d) {
    if (d == pedal) return;
    pedal = d;
    if (!d && !(held == phys)) { held = phys; changed = true; }
  }
  void panic() { if (held.count()) changed = true; held.clear(); phys.clear(); pedal = false; }
};

// Byte stream from a 5-pin DIN input: running status, clock bytes in mid-message, SysEx.
struct Parser {
  uint8_t status = 0, data[2] = {}, n = 0;
  void feed(uint8_t c, State &s) {
    if (c >= 0xF8) return;                              // clock, active sensing...
    if (c >= 0xF0) { status = 0; n = 0; return; }       // SysEx/common cancels running status
    if (c & 0x80) { status = c; n = 0; return; }
    if (!status) return;                                // SysEx payload or joined mid-message
    data[n++] = c;
    const uint8_t t = status & 0xF0;
    const uint8_t need = (t == 0xC0 || t == 0xD0) ? 1 : 2;
    if (n == need) { s.message(status, data[0], need == 2 ? data[1] : 0); n = 0; }
  }
};

}  // namespace midi
