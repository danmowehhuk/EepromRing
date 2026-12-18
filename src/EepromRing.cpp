#include "EepromRing.h"
#include <string.h>
#include "eepromring/Crc32.h"
#include "eepromring/EepromAccess.h"

using namespace eepromring;

namespace {

  // Erased EEPROM's sequence number, which no written entry has.
  const uint32_t ERASED_SEQ = 0xFFFFFFFF;
  const uint8_t SEQ_SIZE = sizeof(uint32_t);
  const uint8_t CRC_SIZE = sizeof(uint32_t);

  void toLittleEndian(uint32_t value, uint8_t* bytes) {
    for (uint8_t i = 0; i < sizeof(value); i++) {
      bytes[i] = static_cast<uint8_t>(value >> (8 * i));
    }
  }

  // Reads a little-endian uint32_t.
  uint32_t readUint32(uint16_t address) {
    uint32_t value = 0;
    for (uint8_t i = 0; i < sizeof(value); i++) {
      value |= static_cast<uint32_t>(EepromAccess::read(address + i)) << (8 * i);
    }
    return value;
  }

}

bool EepromRing::read(void* content) const {
  if (!content || !_begun || !_hasNewest) {
    return false;
  }
  uint8_t* bytes = static_cast<uint8_t*>(content);
  uint16_t address = toSlotAddress(_newestSlot) + SEQ_SIZE;
  for (uint8_t i = 0; i < _contentSize; i++) {
    bytes[i] = EepromAccess::read(address + i);
  }
  return true;
}

bool EepromRing::write(const void* content) {
  if (!content || !_begun) {
    return false;
  }
  toLittleEndian(getNextSeq(), _buffer);
  memcpy(_buffer + SEQ_SIZE, content, _contentSize);
  uint8_t crcOffset = getEntrySize() - CRC_SIZE;
  uint32_t crc = _saltCrc;
  for (uint8_t i = 0; i < crcOffset; i++) {
    crc = Crc32::update(crc, _buffer[i]);
  }
  toLittleEndian(Crc32::finish(crc), _buffer + crcOffset);
  // A write in flight starts over in the same slot, which stays invalid
  // until this entry's CRC is written.
  _writeIndex = 0;
  _writing = true;
  return true;
}

void EepromRing::setUp(uint16_t start, uint8_t slots, uint8_t contentSize, uint8_t* buffer) {
  _start = start;
  _slots = slots;
  _contentSize = contentSize;
  _buffer = buffer;
  _next = nullptr;
  _saltCrc = Crc32::INITIAL;
  _begun = false;
  _hasNewest = false;
  _newestSlot = 0;
  _newestSeq = 0;
  _writeIndex = 0;
  _writing = false;
}

void EepromRing::begin(uint32_t saltCrc) {
  _saltCrc = saltCrc;
  _begun = true;
  _writing = false;
  _writeIndex = 0;
  _hasNewest = false;
  for (uint8_t slot = 0; slot < _slots; slot++) {
    uint32_t seq = getValidSlotSeq(slot);
    if (seq != ERASED_SEQ && (!_hasNewest || seq > _newestSeq)) {
      _hasNewest = true;
      _newestSlot = slot;
      _newestSeq = seq;
    }
  }
}

bool EepromRing::poll() {
  bool wrote = false;
  if (_writing && EepromAccess::isReady()) {
    uint8_t slot = getNextSlot();
    EepromAccess::update(toSlotAddress(slot) + _writeIndex, _buffer[_writeIndex]);
    _writeIndex++;
    if (_writeIndex == getEntrySize()) {
      _newestSeq = getNextSeq();
      _newestSlot = slot;
      _hasNewest = true;
      _writing = false;
    }
    wrote = true;
  }
  return wrote;
}

bool EepromRing::isWriting() const {
  return _writing;
}

uint8_t EepromRing::getEntrySize() const {
  return _contentSize + ENTRY_OVERHEAD;
}

uint16_t EepromRing::toSlotAddress(uint8_t slot) const {
  return _start + static_cast<uint16_t>(slot) * getEntrySize();
}

uint32_t EepromRing::getValidSlotSeq(uint8_t slot) const {
  uint16_t address = toSlotAddress(slot);
  uint8_t crcOffset = getEntrySize() - CRC_SIZE;
  uint32_t crc = _saltCrc;
  uint32_t seq = 0;
  for (uint8_t i = 0; i < crcOffset; i++) {
    uint8_t value = EepromAccess::read(address + i);
    crc = Crc32::update(crc, value);
    if (i < SEQ_SIZE) {
      seq |= static_cast<uint32_t>(value) << (8 * i);
    }
  }
  uint32_t result = ERASED_SEQ;
  if (Crc32::finish(crc) == readUint32(address + crcOffset)) {
    result = seq;
  }
  return result;
}

uint32_t EepromRing::getNextSeq() const {
  return _hasNewest ? _newestSeq + 1 : 0;
}

uint8_t EepromRing::getNextSlot() const {
  return _hasNewest ? (_newestSlot + 1) % _slots : 0;
}
