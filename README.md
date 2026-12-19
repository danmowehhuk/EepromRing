# EepromRing

A wear-leveling ring of fixed-size entries in AVR EEPROM. Each entry holds
its content and a sequence number, and is checked by a CRC-32.

- Each write goes to the next slot, so wear spreads over the whole ring.
- A write cut short by power loss is ignored: reads return the entry
  before it.
- Writes go a byte per poll, so they never block the loop.

- **Arduino path**: uses the core's EEPROM library.
- **`NO_ARDUINO`+`HAL_AVR` path**: uses [BareMetalHAL](https://github.com/danmowehhuk/BareMetalHAL).

## Usage

```cpp
#include <EepromRings.h>

EepromRings eeprom;                       // rings start at address 0
EepromRing* settings = nullptr;

void setup() {
  settings = eeprom.newRing(11, 4);       // 11 slots of 4-byte content
  EepromRing* history = eeprom.newRing(30, 40);  // placed right after it
  if (!settings || !history) {
    // doesn't fit, or out of memory
  }
  eeprom.begin();                         // or begin(salt)
  uint32_t value;
  if (settings && settings->read(&value)) {
    // value holds the newest entry
  }
}

void loop() {
  eeprom.poll();                          // writes one byte when the EEPROM is ready
  // ...
  // settings->write(&value);             // returns at once
}
```

- `newRing()` takes at least 2 slots and 1 to `MAX_CONTENT_SIZE` (247)
  bytes of content. It returns `nullptr` if a parameter is out of range,
  the ring doesn't fit in EEPROM, `begin()` was already called, or memory
  ran out. Make every ring before `begin()`.
- The rings belong to the `EepromRings`: they live as long as it does,
  and it deletes them.
- A ring takes `slots * (contentSize + 8)` bytes; `getUsedBytes()` says
  where the rings end.
- A write goes into the ring's next slot, a byte per `poll()` (about
  3.4 ms a byte). `read()` returns the previous entry until the new one's
  last byte is written; `isWriting()` is false once every ring is done. A
  write while one is in flight starts over with the new content.
- Each entry is `[sequence number][content][CRC-32]`. A write cut short by
  power loss fails its CRC, so `read()` returns the entry before it.
- A **salt** passed to `begin()` is mixed into every entry's CRC. Entries
  written under another salt can't be read, so the salt can tie the stored
  entries to something else, such as a removable storage device's id. Call
  `begin()` again to switch salts; it drops a write still in flight.
- Entries don't record which ring wrote them. If you change the rings'
  layout (their order, slots or content sizes), change the salt too, or a
  ring may read an entry another ring wrote where its slots now sit.
