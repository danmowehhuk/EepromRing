#include <Arduino.h>
#include <EepromRingTests.h>

void setup() {
  Serial.begin(9600);
  runEepromRingTests();
}

void loop() {}
