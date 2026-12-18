#ifndef EEPROMRING_CRC32_H
#define EEPROMRING_CRC32_H

#include <stdint.h>

namespace eepromring {

  // The common reflected CRC-32, computed a bit at a time so it needs no
  // table in RAM or flash.
  namespace Crc32 {

    const uint32_t INITIAL = 0xFFFFFFFF;
    const uint32_t POLYNOMIAL = 0xEDB88320;

    inline uint32_t update(uint32_t crc, uint8_t byte) {
      crc ^= byte;
      for (uint8_t bit = 0; bit < 8; bit++) {
        if (crc & 1) {
          crc = (crc >> 1) ^ POLYNOMIAL;
        } else {
          crc >>= 1;
        }
      }
      return crc;
    }

    inline uint32_t finish(uint32_t crc) {
      return ~crc;
    }

  }

}

#endif
