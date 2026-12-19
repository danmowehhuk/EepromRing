#include "EepromRings.h"

EepromRings::EepromRings(uint16_t /* startAddress */) {}

EepromRings::~EepromRings() {}

EepromRing* EepromRings::newRing(uint8_t /* slots */, uint8_t /* contentSize */) {
  return nullptr;
}

uint16_t EepromRings::getUsedBytes() const {
  return 0;
}

void EepromRings::begin(const char* /* salt */) {}

void EepromRings::poll() {}

bool EepromRings::isWriting() const {
  return false;
}
