# EepromRing

A wear-leveling ring of fixed-size entries in AVR EEPROM. Each entry holds
its content and a 32-bit tag, and is checked by a CRC.

- Each write goes to the next slot, so wear spreads over the whole ring.
- A write cut short by power loss is ignored: reads return the entry
  before it.
- Writes go a byte per poll, so they never block the loop.

- **Arduino path**: uses the core's EEPROM library.
- **`NO_ARDUINO`+`HAL_AVR` path**: uses [BareMetalHAL](https://github.com/danmowehhuk/BareMetalHAL).
