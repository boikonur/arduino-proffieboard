// Emulator fixture. Keep the loop, callback and manual API visible to Unicorn.
#include <stm32l4_system.h>

extern "C" int probeEnable(uint32_t ms) {
    return STM32.wdtEnable(ms);
}

extern "C" void probeRefresh() {
    STM32.wdtReset();
}

extern "C" void probeClock() {
    stm32l4_system_lsi_enable();
    stm32l4_system_lsi_disable();
}

extern "C" void probeSerial() {}

volatile uint32_t manualStage;

void setup() {
    asm volatile ("" : : "r" (probeEnable), "r" (probeRefresh), "r" (probeClock));
    serialEventCallback = probeSerial;
    if (manualStage == 1) probeEnable(1000);
}

void loop() {
    if (manualStage == 2) {
        manualStage = 0;
        probeEnable(1000);
    }
}
