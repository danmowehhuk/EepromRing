#ifndef EEPROM_RING_TESTS_H
#define EEPROM_RING_TESTS_H

#include <stdlib.h>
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

  // Polls until no ring is writing; returns false if that never happens.
  bool finishWrites(EepromRings& rings) {
    const uint32_t MAX_POLLS = 100000;
    uint32_t polls = 0;
    while (rings.isWriting() && polls < MAX_POLLS) {
      rings.poll();
      polls++;
    }
    return !rings.isWriting();
  }

  // Waits before each poll, so each writes exactly one byte.
  void pollBytes(EepromRings& rings, uint8_t count) {
    for (uint8_t i = 0; i < count; i++) {
      waitUntilReady();
      rings.poll();
    }
    waitUntilReady();
  }

  bool writeAndFinish(EepromRings& rings, EepromRing* ring, uint32_t value) {
    return ring && ring->write(&value) && finishWrites(rings);
  }

  bool regionIs(uint16_t start, uint16_t length, uint8_t value) {
    bool matches = true;
    for (uint16_t i = 0; i < length && matches; i++) {
      matches = EepromAccess::read(start + i) == value;
    }
    return matches;
  }

  // Returns true if the ring's newest entry, read after a reboot, holds
  // value: a fresh EepromRings over the same layout.
  bool readsAfterReboot(uint16_t start, uint8_t slots, uint32_t value) {
    EepromRings rings(start);
    EepromRing* ring = rings.newRing(slots, 4);
    rings.begin();
    return reads(ring, value);
  }

  // Fills the heap with blocks, each holding a pointer to the one before,
  // so the next allocation fails. Returns the last block, for freeHeap().
  void* fillHeap() {
    void* blocks = nullptr;
    for (uint16_t size = 256; size >= sizeof(void*); size /= 2) {
      void* block = malloc(size);
      while (block) {
        *static_cast<void**>(block) = blocks;
        blocks = block;
        block = malloc(size);
      }
    }
    return blocks;
  }

  void freeHeap(void* blocks) {
    while (blocks) {
      void* next = *static_cast<void**>(blocks);
      free(blocks);
      blocks = next;
    }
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

  void testOutOfMemoryRefused(TestInvocation* t) {
    t->setName(F("newRing() out of memory is refused"));
    fillRegion(BASE, 2 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    // Once freed, a hole that fits a ring but not a large buffer.
    void* hole = malloc(sizeof(EepromRing));
    void* blocks = fillHeap();
    EepromRing* noRing = rings.newRing(2, 4);
    free(hole);
    EepromRing* noBuffer = rings.newRing(2, EepromRings::MAX_CONTENT_SIZE);
    // Only fits if newRing() deleted the ring whose buffer failed.
    void* holeAgain = malloc(sizeof(EepromRing));
    bool ringDeleted = holeAgain != nullptr;
    free(holeAgain);
    freeHeap(blocks);
    t->verify(hole != nullptr, F("the hole should be allocated"));
    t->verify(noRing == nullptr, F("no memory for the ring: should be refused"));
    t->verify(noBuffer == nullptr, F("no memory for the buffer: should be refused"));
    t->verify(ringDeleted, F("the ring whose buffer failed should be deleted"));
    t->verify(rings.getUsedBytes() == 0, F("refused rings should take no space"));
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

  void testWriteBeforeBeginRefused(TestInvocation* t) {
    t->setName(F("write() before begin() is refused"));
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(2, 4);
    uint32_t value = 1;
    t->verify(ring && !ring->write(&value), F("write() before begin() should be refused"));
    t->verify(!rings.isWriting(), F("nothing should be writing"));
  }

  void testWriteNullRefused(TestInvocation* t) {
    t->setName(F("write(nullptr) is refused"));
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(2, 4);
    rings.begin();
    t->verify(ring && !ring->write(nullptr), F("write(nullptr) should be refused"));
    t->verify(!rings.isWriting(), F("nothing should be writing"));
  }

  void testIsWritingUntilDone(TestInvocation* t) {
    t->setName(F("isWriting() is true until the write is done"));
    fillRegion(BASE, 2 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(2, 4);
    rings.begin();
    t->verify(!rings.isWriting(), F("nothing should be writing before write()"));
    uint32_t value = 1;
    t->verify(ring && ring->write(&value), F("write() should be accepted"));
    t->verify(rings.isWriting(), F("isWriting() should be true after write()"));
    t->verify(finishWrites(rings), F("the write should finish"));
  }

  void testReadBackAfterReboot(TestInvocation* t) {
    t->setName(F("A write reads back after a reboot"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    {
      EepromRings rings(BASE);
      EepromRing* ring = rings.newRing(3, 4);
      rings.begin();
      t->verify(writeAndFinish(rings, ring, 42), F("the write should finish"));
      t->verify(reads(ring, 42), F("expected 42 before the reboot"));
    }
    t->verify(readsAfterReboot(BASE, 3, 42), F("expected 42 after the reboot"));
  }

  void testNewestWrittenWins(TestInvocation* t) {
    t->setName(F("The newest write wins"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin();
    for (uint32_t value = 1; value <= 3; value++) {
      t->verify(writeAndFinish(rings, ring, value), F("each write should finish"));
    }
    t->verify(reads(ring, 3), F("expected the last write"));
  }

  void testWrapsAround(TestInvocation* t) {
    t->setName(F("The ring wraps around"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    {
      EepromRings rings(BASE);
      EepromRing* ring = rings.newRing(3, 4);
      rings.begin();
      for (uint32_t value = 1; value <= 5; value++) {
        t->verify(writeAndFinish(rings, ring, value), F("each write should finish"));
      }
      t->verify(reads(ring, 5), F("expected the last write"));
    }
    t->verify(readsAfterReboot(BASE, 3, 5), F("expected the last write after a reboot"));
  }

  void testTornWriteKeepsPrevious(TestInvocation* t) {
    t->setName(F("A torn write keeps the entry before it"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    {
      EepromRings rings(BASE);
      EepromRing* ring = rings.newRing(3, 4);
      rings.begin();
      t->verify(writeAndFinish(rings, ring, 7), F("the first write should finish"));
      uint32_t value = 8;
      t->verify(ring && ring->write(&value), F("the second write should start"));
      pollBytes(rings, 5);
    }
    t->verify(readsAfterReboot(BASE, 3, 7), F("expected the entry before the torn one"));
  }

  void testTornSlotWrittenNext(TestInvocation* t) {
    t->setName(F("A torn write's slot is written next"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    {
      EepromRings rings(BASE);
      EepromRing* ring = rings.newRing(3, 4);
      rings.begin();
      writeAndFinish(rings, ring, 7);
      uint32_t value = 8;
      ring->write(&value);
      pollBytes(rings, 5);
    }
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin();
    t->verify(writeAndFinish(rings, ring, 9), F("the write should finish"));
    t->verify(reads(ring, 9), F("expected the new write"));
    t->verify(regionIs(BASE + 2 * ENTRY_SIZE_4, ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS), F("slot 2 should be untouched"));
  }

  void testErasedSeqSlotWrittenNext(TestInvocation* t) {
    t->setName(F("An erased-seq entry's slot is written next"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    writeEntry(BASE, "", 1, 6);
    writeEntry(BASE + ENTRY_SIZE_4, "", ERASED_SEQ, 7);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin();
    t->verify(writeAndFinish(rings, ring, 8), F("the write should finish"));
    t->verify(reads(ring, 8), F("expected the new write"));
    t->verify(regionIs(BASE + 2 * ENTRY_SIZE_4, ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS), F("slot 2 should be untouched"));
  }

  void testReadDuringWriteReturnsPrevious(TestInvocation* t) {
    t->setName(F("read() during a write returns the previous entry"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin();
    writeAndFinish(rings, ring, 1);
    uint32_t value = 2;
    t->verify(ring && ring->write(&value), F("the write should start"));
    pollBytes(rings, 3);
    t->verify(reads(ring, 1), F("expected the previous entry mid-write"));
    t->verify(finishWrites(rings), F("the write should finish"));
    t->verify(reads(ring, 2), F("expected the new entry once written"));
  }

  void testRestartedWriteKeepsOnlyNew(TestInvocation* t) {
    t->setName(F("A restarted write keeps only the new content"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    {
      EepromRings rings(BASE);
      EepromRing* ring = rings.newRing(3, 4);
      rings.begin();
      writeAndFinish(rings, ring, 1);
      uint32_t value = 2;
      ring->write(&value);
      pollBytes(rings, 3);
      value = 3;
      t->verify(ring->write(&value), F("the restart should be accepted"));
      t->verify(finishWrites(rings), F("the write should finish"));
      t->verify(reads(ring, 3), F("expected the restarted content"));
    }
    t->verify(readsAfterReboot(BASE, 3, 3), F("expected the restarted content after a reboot"));
    t->verify(regionIs(BASE + 2 * ENTRY_SIZE_4, ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS), F("the restart should reuse the same slot"));
  }

  void testTwoRingsPolledTogether(TestInvocation* t) {
    t->setName(F("Two rings polled together both finish"));
    fillRegion(BASE, 6 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    EepromRing* a = rings.newRing(3, 4);
    EepromRing* b = rings.newRing(3, 4);
    rings.begin();
    uint32_t valueA = 10;
    uint32_t valueB = 20;
    t->verify(a && b && a->write(&valueA) && b->write(&valueB), F("both writes should start"));
    t->verify(finishWrites(rings), F("both writes should finish"));
    t->verify(reads(a, 10) && reads(b, 20), F("each ring should read its own write"));
    EepromRings rebooted(BASE);
    EepromRing* a2 = rebooted.newRing(3, 4);
    EepromRing* b2 = rebooted.newRing(3, 4);
    rebooted.begin();
    t->verify(reads(a2, 10) && reads(b2, 20), F("each ring should read its own write after a reboot"));
  }

  void testBeginAgainWithOtherSalt(TestInvocation* t) {
    t->setName(F("begin() again switches salts"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin("A");
    writeAndFinish(rings, ring, 1);
    writeAndFinish(rings, ring, 2);
    rings.begin("B");
    t->verify(readsNothing(ring), F("salt B should read nothing yet"));
    // With nothing under B, B's entry goes in slot 0, over A's older entry.
    t->verify(writeAndFinish(rings, ring, 3), F("salt B's write should finish"));
    rings.begin("A");
    t->verify(reads(ring, 2), F("salt A should still read its newest entry"));
    rings.begin("B");
    t->verify(reads(ring, 3), F("salt B should read its own entry"));
  }

  void testSwitchBackReadsOlderEntry(TestInvocation* t) {
    t->setName(F("Switching salts back can read an older entry"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin("A");
    bool finished = true;
    for (uint32_t value = 1; value <= 4 && finished; value++) {
      finished = writeAndFinish(rings, ring, value);
    }
    t->verify(finished, F("salt A's writes should finish"));
    // A's newest entry, 4, is in slot 0. B has no entries, so its first
    // goes in slot 0, over it.
    rings.begin("B");
    t->verify(writeAndFinish(rings, ring, 100), F("salt B's write should finish"));
    uint32_t slot0Content = 0;
    for (uint8_t i = 0; i < sizeof(slot0Content); i++) {
      slot0Content |= static_cast<uint32_t>(EepromAccess::read(BASE + sizeof(uint32_t) + i)) << (8 * i);
    }
    t->verify(slot0Content == 100, F("salt B's first entry should go in slot 0"));
    rings.begin("A");
    t->verify(reads(ring, 3), F("salt A should read its older entry, 3"));
  }

  void testBeginDropsWriteInFlight(TestInvocation* t) {
    t->setName(F("begin() drops a write in flight"));
    fillRegion(BASE, 3 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(3, 4);
    rings.begin();
    writeAndFinish(rings, ring, 1);
    uint32_t value = 2;
    ring->write(&value);
    pollBytes(rings, 3);
    rings.begin();
    t->verify(!rings.isWriting(), F("begin() should drop the write"));
    uint8_t before[ENTRY_SIZE_4];
    for (uint8_t i = 0; i < ENTRY_SIZE_4; i++) {
      before[i] = EepromAccess::read(BASE + ENTRY_SIZE_4 + i);
    }
    pollBytes(rings, 50);
    bool unchanged = true;
    for (uint8_t i = 0; i < ENTRY_SIZE_4 && unchanged; i++) {
      unchanged = EepromAccess::read(BASE + ENTRY_SIZE_4 + i) == before[i];
    }
    t->verify(unchanged, F("a dropped write should write no more bytes"));
    t->verify(reads(ring, 1), F("expected the entry before the dropped write"));
  }

  void testPollBeforeBeginHarmless(TestInvocation* t) {
    t->setName(F("poll() before begin() does nothing"));
    fillRegion(BASE, 2 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings empty(BASE);
    pollBytes(empty, 10);
    t->verify(!empty.isWriting(), F("no rings: nothing should be writing"));
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(2, 4);
    uint32_t value = 1;
    t->verify(ring && !ring->write(&value), F("write() before begin() should be refused"));
    pollBytes(rings, 10);
    t->verify(!rings.isWriting(), F("not begun: nothing should be writing"));
    t->verify(regionIs(BASE, 2 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS), F("EEPROM should be untouched"));
  }

  void testWriteRingEndingAtLastByte(TestInvocation* t) {
    t->setName(F("A ring at EEPROM's end wraps and reads back"));
    uint16_t start = EepromAccess::getSize() - 2 * ENTRY_SIZE_4;
    fillRegion(start, 2 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    {
      EepromRings rings(start);
      EepromRing* ring = rings.newRing(2, 4);
      rings.begin();
      for (uint32_t value = 1; value <= 3; value++) {
        t->verify(writeAndFinish(rings, ring, value), F("each write should finish"));
      }
    }
    t->verify(readsAfterReboot(start, 2, 3), F("expected the last write after a reboot"));
  }

  void testRingsTakeTurns(TestInvocation* t) {
    t->setName(F("Rings take turns writing"));
    fillRegion(BASE, 6 * ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS);
    EepromRings rings(BASE);
    EepromRing* a = rings.newRing(3, 4);
    EepromRing* b = rings.newRing(3, 4);
    rings.begin();
    uint32_t valueA = 10;
    uint32_t valueB = 20;
    t->verify(a && b && a->write(&valueA) && b->write(&valueB), F("both writes should start"));
    pollBytes(rings, 4);
    t->verify(!regionIs(BASE, ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS), F("a should have written bytes"));
    t->verify(!regionIs(BASE + 3 * ENTRY_SIZE_4, ENTRY_SIZE_4, EEPROM_ERASED_FOR_TESTS), F("b should have written bytes too"));
    t->verify(finishWrites(rings), F("both writes should finish"));
  }

  void testMaxContentSizeHasAddress(TestInvocation* t) {
    t->setName(F("MAX_CONTENT_SIZE can be bound to a reference"));
    // A volatile pointer makes the compiler take the constant's address.
    const uint8_t* volatile max = &EepromRings::MAX_CONTENT_SIZE;
    t->verify(*max == 247, F("MAX_CONTENT_SIZE should be 247"));
  }

  void testMaxContentReadsBack(TestInvocation* t) {
    t->setName(F("MAX_CONTENT_SIZE entries read back"));
    const uint8_t size = EepromRings::MAX_CONTENT_SIZE;
    const uint8_t entrySize = size + ENTRY_OVERHEAD;
    fillRegion(BASE, 2 * entrySize, EEPROM_ERASED_FOR_TESTS);
    uint8_t content[EepromRings::MAX_CONTENT_SIZE];
    {
      EepromRings rings(BASE);
      EepromRing* ring = rings.newRing(2, size);
      rings.begin();
      bool finished = ring != nullptr;
      // Three writes, so the ring wraps.
      for (uint8_t value = 1; value <= 3 && finished; value++) {
        for (uint8_t i = 0; i < size; i++) {
          content[i] = i + value;
        }
        finished = ring->write(content);
        pollBytes(rings, entrySize);
        finished = finished && !rings.isWriting();
      }
      t->verify(finished, F("each write should finish"));
    }
    EepromRings rings(BASE);
    EepromRing* ring = rings.newRing(2, size);
    rings.begin();
    uint8_t got[EepromRings::MAX_CONTENT_SIZE];
    memset(got, 0, size);
    t->verify(ring && ring->read(got) && memcmp(got, content, size) == 0, F("expected the last write after a reboot"));
  }

  void runEepromRingTests() {
    TestFunction tests[] = {
      testBadConfigsRefused,
      testCrc32CheckValue,
      testRingsBackToBack,
      testRefusedRingTakesNoSpace,
      testOutOfMemoryRefused,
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
      testRingEndingAtLastByte,
      testWriteBeforeBeginRefused,
      testWriteNullRefused,
      testIsWritingUntilDone,
      testReadBackAfterReboot,
      testNewestWrittenWins,
      testWrapsAround,
      testTornWriteKeepsPrevious,
      testTornSlotWrittenNext,
      testErasedSeqSlotWrittenNext,
      testReadDuringWriteReturnsPrevious,
      testRestartedWriteKeepsOnlyNew,
      testTwoRingsPolledTogether,
      testBeginAgainWithOtherSalt,
      testSwitchBackReadsOlderEntry,
      testBeginDropsWriteInFlight,
      testPollBeforeBeginHarmless,
      testWriteRingEndingAtLastByte,
      testRingsTakeTurns,
      testMaxContentSizeHasAddress,
      testMaxContentReadsBack
    };
    runTestSuiteShowMem(tests);
  }

}

#endif
