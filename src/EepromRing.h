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

    // Reads the content of the newest entry. An entry still being written
    // isn't read; the one before it is. Waits for a byte that
    // EepromRings::poll() started writing, up to about 3.4 ms, so read once
    // and keep the content rather than reading every loop.
    // Params:
    //   content - a buffer of the ring's contentSize bytes; filled with the
    //             newest entry's content, or left as it was if this returns
    //             false
    // Returns true if content was filled, false before EepromRings::begin(),
    // if no entry was written under the salt, or for a null buffer.
    bool read(void* content) const;

    // Starts writing an entry. A write still in flight starts over with this
    // content, so only the latest is written.
    // Params:
    //   content - the ring's contentSize bytes to write; copied, so the
    //             buffer can change once this returns
    // Returns true once the entry is queued; it's stored when
    // EepromRings::poll() writes its last byte. Returns false before
    // EepromRings::begin() or for a null buffer.
    bool write(const void* content);

  private:
    friend class EepromRings;

    // The sequence number and the CRC around an entry's content.
    static const uint8_t ENTRY_OVERHEAD = 2 * sizeof(uint32_t);

    // No default member initializers, so the constructor stays trivial;
    // setUp() sets every field.
    uint16_t _start;
    uint8_t _slots;
    uint8_t _contentSize;
    uint8_t* _buffer;
    EepromRing* _next;
    uint32_t _saltCrc;
    bool _begun;
    bool _hasNewest;
    uint8_t _newestSlot;
    uint32_t _newestSeq;
    uint8_t _writeIndex;
    bool _writing;

    // Trivial, so new EepromRing writes nothing before EepromRings checks
    // the pointer: avr-g++ doesn't check a new-expression for null.
    EepromRing() = default;

    // Private, so only the EepromRings that owns the ring deletes it.
    ~EepromRing() = default;

    // Params:
    //   start       - the first slot's address
    //   slots       - how many slots
    //   contentSize - each entry's content size
    //   buffer      - getEntrySize() bytes for the entry being written
    void setUp(uint16_t start, uint8_t slots, uint8_t contentSize, uint8_t* buffer);

    // Finds the newest valid entry under the salt and drops any write in
    // flight.
    // Params:
    //   saltCrc - the CRC state after the salt's bytes
    void begin(uint32_t saltCrc);

    // Writes the next byte of the entry in flight, if the EEPROM is ready.
    // The entry becomes the newest once its last byte is written.
    // Returns true if a byte was written.
    bool poll();

    bool isWriting() const;
    uint8_t getEntrySize() const;
    uint16_t toSlotAddress(uint8_t slot) const;

    // Reads the slot's entry once, checking its CRC under the salt.
    // Params:
    //   slot - 0 to the slot count minus one
    // Returns the entry's sequence number, or erased EEPROM's (0xFFFFFFFF,
    // which no valid entry has) if the CRC doesn't match.
    uint32_t getValidSlotSeq(uint8_t slot) const;

    uint32_t getNextSeq() const;
    uint8_t getNextSlot() const;
};

#endif
