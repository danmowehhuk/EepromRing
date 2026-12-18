#ifndef EEPROM_RING_TESTS_H
#define EEPROM_RING_TESTS_H

#include <string.h>
#include <TestTool.h>
#include <EepromRings.h>
#include <eepromring/Crc32.h>
#include <eepromring/EepromAccess.h>

using namespace eepromring;

namespace {

  const uint16_t BASE = 0x0100;
  // A sequence number and a CRC-32 around the content.
  const uint8_t ENTRY_OVERHEAD = 8;
  const uint8_t ENTRY_SIZE_4 = 4 + ENTRY_OVERHEAD;
  const uint32_t ERASED_SEQ = 0xFFFFFFFF;
  const uint8_t EEPROM_ERASED_FOR_TESTS = 0xFF;

  void waitUntilReady() {
    while (!EepromAccess::isReady()) {}
  }

  void writeBytes(uint16_t address, const uint8_t* bytes, uint8_t length) {
    for (uint8_t i = 0; i < length; i++) {
      waitUntilReady();
      EepromAccess::update(address + i, bytes[i]);
    }
    waitUntilReady();
  }

  void fillRegion(uint16_t start, uint16_t length, uint8_t value) {
    for (uint16_t i = 0; i < length; i++) {
      waitUntilReady();
      EepromAccess::update(start + i, value);
    }
    waitUntilReady();
  }

  // Writes a whole entry by hand, as the library lays one out.
  void writeEntry(uint16_t address, const char* salt, uint32_t seq, const void* content, uint8_t length) {
    uint8_t entry[32];
    memcpy(entry, &seq, sizeof(seq));
    memcpy(entry + sizeof(seq), content, length);
    uint32_t crc = Crc32::INITIAL;
    for (uint8_t i = 0; salt[i]; i++) {
      crc = Crc32::update(crc, salt[i]);
    }
    for (uint8_t i = 0; i < sizeof(seq) + length; i++) {
      crc = Crc32::update(crc, entry[i]);
    }
    crc = Crc32::finish(crc);
    memcpy(entry + sizeof(seq) + length, &crc, sizeof(crc));
    writeBytes(address, entry, length + ENTRY_OVERHEAD);
  }

  void writeEntry(uint16_t address, const char* salt, uint32_t seq, uint32_t value) {
    writeEntry(address, salt, seq, &value, sizeof(value));
  }

  // Returns true if the ring's newest entry holds value.
  bool reads(EepromRing* ring, uint32_t value) {
    uint32_t content = 0;
    return ring && ring->read(&content) && content == value;
  }

  bool readsNothing(EepromRing* ring) {
    uint32_t content = 0;
    return ring && !ring->read(&content);
  }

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
    t->verify(nearEnd.getUsedBytes() == 0, F("a ring past the end should take no space"));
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

  void testRingsBackToBack(TestInvocation* t) {
    t->setName(F("Rings are placed back to back"));
    fillRegion(BASE, 72, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    EepromRing* a = rings.newRing(3, 4);
    EepromRing* b = rings.newRing(2, 10);
    t->verify(a && b, F("both rings should fit"));
    t->verify(rings.getUsedBytes() == 3 * 12 + 2 * 18, F("rings should take 72 bytes"));
    const uint8_t content[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    writeEntry(BASE + 36, "", 0, content, sizeof(content));
    rings.begin();
    uint8_t got[10] = {0};
    t->verify(b && b->read(got) && memcmp(got, content, sizeof(content)) == 0, F("b should start right after a"));
    t->verify(readsNothing(a), F("a should not read b's entry"));
  }

  void testRefusedRingTakesNoSpace(TestInvocation* t) {
    t->setName(F("A refused ring takes no space"));
    fillRegion(BASE, 2 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    t->verify(rings.newRing(1, 4) == nullptr, F("1 slot should be refused"));
    EepromRing* ring = rings.newRing(2, 4);
    writeEntry(BASE, "", 0, 5);
    rings.begin();
    t->verify(reads(ring, 5), F("the next ring should start at the start address"));
  }

  void testNewRingAfterBeginRefused(TestInvocation* t) {
    t->setName(F("newRing() after begin() is refused"));
    EepromRings rings(BASE);
    rings.begin();
    t->verify(rings.newRing(2, 4) == nullptr, F("a ring made after begin() should be refused"));
  }

  void testReadBeforeBeginRefused(TestInvocation* t) {
    t->setName(F("read() before begin() is refused"));
    fillRegion(BASE, 2 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(2, 4);
    writeEntry(BASE, "", 0, 5);
    uint32_t content = 99;
    t->verify(ring && !ring->read(&content), F("read() before begin() should be refused"));
    t->verify(content == 99, F("the buffer should be left as it was"));
  }

  void testErasedRingReadsNothing(TestInvocation* t) {
    t->setName(F("An erased ring reads nothing"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin();
    t->verify(readsNothing(ring), F("an erased ring should read nothing"));
  }

  void testZeroedRingReadsNothing(TestInvocation* t) {
    t->setName(F("A zeroed ring reads nothing"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, 0x00);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin();
    t->verify(readsNothing(ring), F("a zeroed ring should read nothing"));
  }

  void testNewestEntryWins(TestInvocation* t) {
    t->setName(F("The newest entry wins"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    writeEntry(BASE, "", 1, 11);
    writeEntry(BASE + ENTRY_SIZE_4, "", 2, 22);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin();
    t->verify(reads(ring, 22), F("expected the entry with the higher sequence number"));
  }

  void testOtherSaltNotRead(TestInvocation* t) {
    t->setName(F("Another salt's entry isn't read"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    writeEntry(BASE, "A", 0, 5);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin("B");
    t->verify(readsNothing(ring), F("salt B should not read salt A's entry"));
    rings.begin("A");
    t->verify(reads(ring, 5), F("salt A should read its own entry"));
  }

  void testTornEntryIgnored(TestInvocation* t) {
    t->setName(F("A torn entry is ignored"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    writeEntry(BASE, "", 1, 11);
    writeEntry(BASE + ENTRY_SIZE_4, "", 2, 22);
    uint16_t lastByte = BASE + 2 * ENTRY_SIZE_4 - 1;
    uint8_t complemented = ~EepromAccess::read(lastByte);
    writeBytes(lastByte, &complemented, 1);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin();
    t->verify(reads(ring, 11), F("expected the entry before the torn one"));
  }

  void testErasedSeqIgnored(TestInvocation* t) {
    t->setName(F("An erased sequence number is ignored"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    writeEntry(BASE, "", 1, 6);
    writeEntry(BASE + ENTRY_SIZE_4, "", ERASED_SEQ, 7);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin();
    t->verify(reads(ring, 6), F("an entry with an erased sequence number should not win"));
  }

  void testAdjacentRingsApart(TestInvocation* t) {
    t->setName(F("Adjacent rings don't share entries"));
    fillRegion(BASE, 6 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    writeEntry(BASE + 3 * ENTRY_SIZE_4, "", 3, 5);
    EepromRings rings(BASE);
    EepromRing* x = rings.newRing(3, 4);
    EepromRing* y = rings.newRing(3, 4);
    rings.begin();
    t->verify(readsNothing(x), F("x should not read past its last slot"));
    t->verify(reads(y, 5), F("y should read its own entry"));
  }

  void testNullContentRefused(TestInvocation* t) {
    t->setName(F("A null content buffer is refused"));
    fillRegion(BASE, 2 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    writeEntry(BASE, "", 0, 5);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(2, 4);
    rings.begin();
    t->verify(ring && !ring->read(nullptr), F("read(nullptr) should be refused"));
  }

  void testDefaultAndNullSaltMatch(TestInvocation* t) {
    t->setName(F("The default salt and a null salt match"));
    fillRegion(BASE, 2 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    writeEntry(BASE, "", 0, 5);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(2, 4);
    rings.begin();
    t->verify(reads(ring, 5), F("begin() should read an entry written under \"\""));
    rings.begin(nullptr);
    t->verify(reads(ring, 5), F("begin(nullptr) should read an entry written under \"\""));
  }

  void testRingEndingAtLastByte(TestInvocation* t) {
    t->setName(F("A ring can end at EEPROM's last byte"));
    uint16_t start = EepromAccess::getSize() - 2 * ENTRY_SIZE_4;
    fillRegion(start, 2 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    writeEntry(start + ENTRY_SIZE_4, "", 0, 8);
    EepromRings rings(start);
    EepromRing* ring = rings.newRing(2, 4);
    t->verify(ring != nullptr, F("a ring ending at the last byte should fit"));
    t->verify(rings.getUsedBytes() == 2 * ENTRY_SIZE_4, F("it should take 24 bytes"));
    rings.begin();
    t->verify(reads(ring, 8), F("its last slot should read back"));
  }

  void runEepromRingTests() {
    TestFunction tests[] = {
      testBadConfigsRefused,
      testCrc32CheckValue,
      testRingsBackToBack,
      testRefusedRingTakesNoSpace,
      testNewRingAfterBeginRefused,
      testReadBeforeBeginRefused,
      testErasedRingReadsNothing,
      testZeroedRingReadsNothing,
      testNewestEntryWins,
      testOtherSaltNotRead,
      testTornEntryIgnored,
      testErasedSeqIgnored,
      testAdjacentRingsApart,
      testNullContentRefused,
      testDefaultAndNullSaltMatch,
      testRingEndingAtLastByte
    };
    runTestSuiteShowMem(tests);
  }

}

#endif
