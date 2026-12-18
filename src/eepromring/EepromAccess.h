#ifndef EEPROMRING_EEPROM_ACCESS_H
#define EEPROMRING_EEPROM_ACCESS_H

#include <stdint.h>

#ifndef NO_ARDUINO
#include <EEPROM.h>
#include <avr/eeprom.h>
#elif defined(HAL_AVR)
#include <BareMetalHAL.h>
#else
#error "EepromRing needs the Arduino core, or NO_ARDUINO with HAL_AVR"
#endif

namespace eepromring {

  // EEPROM bytes through the Arduino core or BareMetalHAL.
  namespace EepromAccess {

    inline uint16_t getSize() {
#ifndef NO_ARDUINO
      return EEPROM.length();
#else
      return BareMetalHAL::EEPROM_SIZE;
#endif
    }

    inline uint8_t read(uint16_t address) {
#ifndef NO_ARDUINO
      return EEPROM.read(address);
#else
      return BareMetalHAL::eepromRead(address);
#endif
    }

    // Writes the byte only if it differs, and returns without waiting for
    // the write to finish.
    inline void update(uint16_t address, uint8_t value) {
#ifndef NO_ARDUINO
      EEPROM.update(address, value);
#else
      BareMetalHAL::eepromUpdate(address, value);
#endif
    }

    // Returns true when no write is in progress.
    inline bool isReady() {
#ifndef NO_ARDUINO
      return eeprom_is_ready();
#else
      return BareMetalHAL::eepromIsReady();
#endif
    }

  }

}

#endif
