#include <BareMetalHAL.h>
#include <EepromRingTests.h>

int main() {
  BareMetalHAL::Uart0::begin(9600);
  BareMetalHAL::timingInit();
  runEepromRingTests();
  while (true) {}
  return 0;
}
