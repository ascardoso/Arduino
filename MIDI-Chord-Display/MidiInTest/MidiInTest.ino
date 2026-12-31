// MidiInTest - shows what arrives at D7 from the 5-pin MIDI input.
// Board: Seeed XIAO RP2040. Serial Monitor: 115200.
// The display is not used and keeps its last picture.

unsigned long lastReport = 0;
unsigned long byteCount = 0;

void setup() {
  Serial.begin(115200);
  Serial1.begin(31250);  // MIDI speed, RX = D7
}

void loop() {
  while (Serial1.available()) {
    int b = Serial1.read();
    byteCount++;
    if (b == 0xF8 || b == 0xFE) continue;  // clock and active sensing: count, don't print
    if (b >= 0x80) Serial.println();       // new message on a new line
    Serial.printf("%02X ", b);
  }

  if (millis() - lastReport >= 2000) {
    lastReport = millis();
    int high = 0;
    for (int i = 0; i < 1000; i++) {
      high += gpio_get(D7);
      delayMicroseconds(2);
    }
    Serial.printf("\n[D7 is %s, %lu bytes so far]\n",
                  high > 900 ? "HIGH" : high < 100 ? "LOW" : "changing", byteCount);
  }
}
