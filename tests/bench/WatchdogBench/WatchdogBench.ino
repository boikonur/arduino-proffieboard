// Physical bench only. Use USB Serial, no SD, and the recovery plan in CASES.md.
// Every stall needs a fresh host command. Nothing is persisted across resets.
static const uint32_t interval = PROFFIEBOARD_WATCHDOG_MS ? PROFFIEBOARD_WATCHDOG_MS : 4000;
static char pending;
static uint32_t startupStatus;

void setup() {
    Serial.begin(115200);
    delay(interval + 1500);  // Longer than the selected timeout, before automatic start.
    startupStatus = IWDG->SR;
}

void serialEvent() {
    int command = Serial.read();
    if (command == '?') {
        Serial.print("WDT ms=");
        Serial.print(PROFFIEBOARD_WATCHDOG_MS);
        Serial.print(" cause=");
        Serial.print(STM32.resetCause());
        Serial.print(" initialSR=");
        Serial.print(startupStatus);
        Serial.print(" sr=");
        Serial.print(IWDG->SR);
        Serial.print(" pr=");
        Serial.print(IWDG->PR);
        Serial.print(" rlr=");
        Serial.print(IWDG->RLR);
        Serial.print(" uptime=");
        Serial.println(millis());
    } else if (command == 'S') {
        Serial.println("serial stall");
        Serial.flush();
        delay(2 * interval);
        Serial.println("serial returned");
    } else if (command == 'L' || command == 'I' || command == 'F' || command == 'M') {
        pending = command;
    }
}

void loop() {
    char command = pending;
    pending = 0;
    if (!command) return;

    Serial.println(command);
    Serial.flush();
    if (command == 'M') {
        // A healthy loop must no longer auto-feed after manual takeover.
        Serial.println(STM32.wdtEnable(2000));
        return;
    }
    if (command == 'I') {
        // Bounded even if the watchdog fails and SysTick cannot advance.
        noInterrupts();
        for (uint32_t i = 0; i < 3 * interval / 10; ++i) delayMicroseconds(10000);
        interrupts();
    } else if (command == 'F') {
        for (unsigned i = 0; i < 4; ++i) {
            delay(interval / 2);
            STM32.wdtReset();
        }
    } else {
        delay(2 * interval);
    }
    Serial.println("loop returned");
}
