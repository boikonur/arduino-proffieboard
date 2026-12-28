// Compile and emulate only. The test entry points are never called on boot.
#include <EEPROM.h>
#include "checks.h"

retained volatile uint32_t counter = 7;
volatile uint8_t sample;

void setup() {
    // Keep the entry points reachable under LTO and --gc-sections.
    asm volatile ("" : : "r" (probeFlash), "r" (probePin), "r" (&counter), "r" (eeprom_read_byte));
}

void loop() {}
