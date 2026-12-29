// Compile and emulate only. The test entry points are never called on boot.
#include <avr/eeprom.h>
#include "checks.h"

retained volatile uint32_t counter = 7;

void setup() {
    // Keep the entry points reachable under LTO and --gc-sections.
    asm volatile ("" : : "r" (probeFlash), "r" (probePin), "r" (&counter),
                  "r" (probeEeprom), "r" (probeAliases), "r" (probeFFT));
#if PROFFIEBOARD_VERSION == 3
    asm volatile ("" : : "r" (stm32l4_sdmmc_high_speed_selected));
#endif
}

void loop() {}
