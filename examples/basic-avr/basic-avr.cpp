// Counts boots in a ring of 8 slots, so each slot takes one write in 8.
#include <BareMetalHAL.h>
#include <EepromRings.h>

using namespace BareMetalHAL;

int main() {
  Uart0::begin(9600);
  EepromRings eeprom;
  EepromRing* bootCount = eeprom.newRing(8, sizeof(uint16_t));
  eeprom.begin();
  if (bootCount) {
    uint16_t count = 0;
    bootCount->read(&count);
    Uart0::print(F("Boot count: "));
    Uart0::println(static_cast<int>(count));
    count++;
    bootCount->write(&count);
    while (eeprom.isWriting()) {
      eeprom.poll();
    }
    Uart0::println(F("Saved"));
  }
  while (true) {}
  return 0;
}
