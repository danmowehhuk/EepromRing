#ifndef EEPROM_RING_H
#define EEPROM_RING_H

#include <stdint.h>

class EepromRings;

// A ring of fixed-size entries in EEPROM, made by EepromRings::newRing().
// A write goes into the ring's next slot, a byte per EepromRings::poll(),
// and can't be read until the last byte is written.
class EepromRing {
  public:
    EepromRing(const EepromRing&) = delete;
    EepromRing& operator=(const EepromRing&) = delete;
    EepromRing(EepromRing&&) = delete;
    EepromRing& operator=(EepromRing&&) = delete;

    // Reads the content of the newest entry.
    // Params:
    //   content - gets the ring's content size in bytes; left as it was if
    //             there's no entry
    // Returns false before EepromRings::begin(), if no entry was written
    // under the salt, or for a null buffer.
    bool read(void* content) const;

    // Starts writing an entry. A write still in flight starts over with this
    // content, so only the latest is written.
    // Params:
    //   content - the ring's content size in bytes; copied, so it can change
    //             once this returns
    // Returns false before EepromRings::begin() or for a null buffer.
    bool write(const void* content);

  private:
    friend class EepromRings;

    // Trivial, so new EepromRing writes nothing before EepromRings checks
    // the pointer: avr-g++ doesn't check a new-expression for null.
    EepromRing() = default;
};

#endif
