#ifndef EEPROM_RING_TESTS_H
#define EEPROM_RING_TESTS_H

#include <TestTool.h>
#include <EepromRings.h>
#include <eepromring/Crc32.h>
#include <eepromring/EepromAccess.h>

using namespace eepromring;

namespace {

  const uint16_t BASE = 0x0100;

  void testBadConfigsRefused(TestInvocation* t) {
    t->setName(F("Bad configs are refused"));
    EepromRings rings(BASE);
    t->verify(rings.newRing(1, 4) == nullptr, F("1 slot should be refused"));
    t->verify(rings.newRing(2, 0) == nullptr, F("empty content should be refused"));
    t->verify(rings.newRing(2, EepromRings::MAX_CONTENT_SIZE + 1) == nullptr, F("too much content should be refused"));
    t->verify(rings.getUsedBytes() == 0, F("refused rings should take no space"));
    // 2 slots of 12 bytes need 24 bytes; this leaves 23.
    EepromRings nearEnd(EepromAccess::getSize() - 23);
    t->verify(nearEnd.newRing(2, 4) == nullptr, F("a ring past the end should be refused"));
  }

  void testCrc32CheckValue(TestInvocation* t) {
    t->setName(F("CRC-32 matches its check value"));
    const char* check = "123456789";
    uint32_t crc = Crc32::INITIAL;
    for (uint8_t i = 0; check[i]; i++) {
      crc = Crc32::update(crc, check[i]);
    }
    t->verify(Crc32::finish(crc) == 0xCBF43926, F("CRC-32 of 123456789 should be 0xCBF43926"));
    t->verify(Crc32::finish(Crc32::INITIAL) == 0, F("CRC-32 of nothing should be 0"));
  }

  void runEepromRingTests() {
    TestFunction tests[] = {
      testBadConfigsRefused,
      testCrc32CheckValue
    };
    runTestSuiteShowMem(tests);
  }

}

#endif
