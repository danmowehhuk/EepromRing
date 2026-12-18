#include "EepromRings.h"
#include "eepromring/Crc32.h"
#include "eepromring/EepromAccess.h"

using namespace eepromring;

// Defined here too, so code that takes its address or a reference links.
const uint8_t EepromRings::MAX_CONTENT_SIZE;

EepromRings::EepromRings(uint16_t startAddress) : _startAddress(startAddress) {}

EepromRings::~EepromRings() {
  EepromRing* ring = _first;
  while (ring) {
    EepromRing* next = ring->_next;
    delete[] ring->_buffer;
    delete ring;
    ring = next;
  }
}

EepromRing* EepromRings::newRing(uint8_t slots, uint8_t contentSize) {
  if (_begun || slots < MIN_SLOTS || contentSize == 0 || contentSize > MAX_CONTENT_SIZE) {
    return nullptr;
  }
  uint8_t entrySize = contentSize + EepromRing::ENTRY_OVERHEAD;
  uint32_t start = static_cast<uint32_t>(_startAddress) + _usedBytes;
  uint32_t end = start + static_cast<uint32_t>(slots) * entrySize;
  if (end > EepromAccess::getSize()) {
    return nullptr;
  }
  EepromRing* ring = new EepromRing;
  if (ring) {
    uint8_t* buffer = new uint8_t[entrySize];
    if (buffer) {
      ring->setUp(static_cast<uint16_t>(start), slots, contentSize, buffer);
      if (_last) {
        _last->_next = ring;
      } else {
        _first = ring;
      }
      _last = ring;
      _usedBytes = static_cast<uint16_t>(end - _startAddress);
    } else {
      delete ring;
      ring = nullptr;
    }
  }
  return ring;
}

uint16_t EepromRings::getUsedBytes() const {
  return _usedBytes;
}

void EepromRings::begin(const char* salt) {
  uint32_t saltCrc = Crc32::INITIAL;
  for (const char* c = salt ? salt : ""; *c; c++) {
    saltCrc = Crc32::update(saltCrc, *c);
  }
  for (EepromRing* ring = _first; ring; ring = ring->_next) {
    ring->begin(saltCrc);
  }
  _begun = true;
}

void EepromRings::poll() {
  EepromRing* start = _nextToPoll ? _nextToPoll : _first;
  EepromRing* ring = start;
  bool wrote = false;
  bool lapped = !ring;
  while (!wrote && !lapped) {
    wrote = ring->poll();
    ring = ring->_next ? ring->_next : _first;
    lapped = ring == start;
  }
  if (wrote) {
    _nextToPoll = ring;
  }
}

bool EepromRings::isWriting() const {
  bool writing = false;
  for (EepromRing* ring = _first; ring && !writing; ring = ring->_next) {
    writing = ring->isWriting();
  }
  return writing;
}
