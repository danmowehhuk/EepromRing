#ifndef EEPROM_RING_TESTS_H
#define EEPROM_RING_TESTS_H

#include <avr/io.h>
#include <TestTool.h>
#include <EepromRings.h>

namespace {

  const uint16_t BASE = 0x0100;
  const uint16_t EEPROM_SIZE_FOR_TESTS = E2END + 1;

  void testBadConfigsRefused(TestInvocation* t) {
    t->setName(F("Bad configs are refused"));
    EepromRings rings(BASE);
    t->verify(rings.newRing(1, 4) == nullptr, F("1 slot should be refused"));
    t->verify(rings.newRing(2, 0) == nullptr, F("empty content should be refused"));
    t->verify(rings.newRing(2, EepromRings::MAX_CONTENT_SIZE + 1) == nullptr, F("too much content should be refused"));
    t->verify(rings.getUsedBytes() == 0, F("refused rings should take no space"));
    // 2 slots of 12 bytes need 24 bytes; this leaves 23.
    EepromRings nearEnd(EEPROM_SIZE_FOR_TESTS - 23);
    t->verify(nearEnd.newRing(2, 4) == nullptr, F("a ring past the end should be refused"));
  }

  void runEepromRingTests() {
    TestFunction tests[] = {
      testBadConfigsRefused
    };
    runTestSuiteShowMem(tests);
  }

}

#endif
