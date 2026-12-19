#ifndef EEPROM_RINGS_H
#define EEPROM_RINGS_H

#include <stdint.h>
#include "EepromRing.h"

// Lays out rings of entries in EEPROM, one after another, and drives their
// writes. Each ring spreads its writes over its slots, and a write cut short
// by power loss leaves the entry before it readable.
//
// Make every ring with newRing(), then call begin(), then poll() every loop.
// The rings live as long as the EepromRings that made them.
class EepromRings {
  public:
    // So an entry's size, content plus its overhead, fits in a uint8_t.
    static const uint8_t MAX_CONTENT_SIZE = 0xFF - EepromRing::ENTRY_OVERHEAD;

    // Params:
    //   startAddress - where the first ring starts
    explicit EepromRings(uint16_t startAddress = 0);

    ~EepromRings();

    EepromRings(const EepromRings&) = delete;
    EepromRings& operator=(const EepromRings&) = delete;
    EepromRings(EepromRings&&) = delete;
    EepromRings& operator=(EepromRings&&) = delete;

    // Places a ring right after the previous one. It takes
    // slots * (contentSize + 8) bytes of EEPROM.
    // Params:
    //   slots       - at least 2; the ring lasts slots times longer than one
    //                 slot would
    //   contentSize - 1 to MAX_CONTENT_SIZE bytes, the same for every entry
    // Returns the ring, or nullptr if a param is out of range, the ring
    // doesn't fit in EEPROM, begin() was already called, or memory ran out.
    EepromRing* newRing(uint8_t slots, uint8_t contentSize);

    // Returns how many bytes of EEPROM the rings take, from startAddress.
    uint16_t getUsedBytes() const;

    // Finds each ring's newest entry under the salt. Call it again with
    // another salt to switch; that drops any write still in flight.
    // Salts share a ring's slots, and a salt with no entries starts at
    // slot 0, whatever it holds. So a salt's first write can overwrite
    // another salt's newest entry, and switching back to that salt then
    // reads an older entry of its own, or nothing.
    // Params:
    //   salt - mixed into every entry's CRC, so entries written under
    //          another salt can't be read; nullptr counts as "". Only read
    //          during this call, so it needn't outlive it.
    void begin(const char* salt = "");

    // Writes the next byte of a ring's entry if the EEPROM is ready. Call it
    // every loop.
    void poll();

    // Returns true while any ring's entry is still being written.
    bool isWriting() const;

  private:
    static const uint8_t MIN_SLOTS = 2;

    uint16_t _startAddress;
    uint16_t _usedBytes = 0;
    EepromRing* _first = nullptr;
    EepromRing* _last = nullptr;
    // The ring poll() offers the next byte to first, so rings take turns.
    EepromRing* _nextToPoll = nullptr;
    bool _begun = false;
};

#endif
