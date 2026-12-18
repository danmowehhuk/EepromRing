// Counts boots in a ring of 8 slots, so each slot takes one write in 8.
#include <EepromRings.h>

EepromRings eeprom;
EepromRing* bootCount = nullptr;
bool saved = false;

void setup() {
  Serial.begin(9600);
  bootCount = eeprom.newRing(8, sizeof(uint16_t));
  eeprom.begin();
  if (bootCount) {
    uint16_t count = 0;
    bootCount->read(&count);
    Serial.print(F("Boot count: "));
    Serial.println(count);
    count++;
    bootCount->write(&count);
  }
}

void loop() {
  eeprom.poll();
  if (bootCount && !saved && !eeprom.isWriting()) {
    saved = true;
    Serial.println(F("Saved"));
  }
}
