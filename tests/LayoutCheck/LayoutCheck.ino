// Deliberately too large when the two EEPROM banks are reserved. Never upload.
#include <EEPROM.h>
#if PROFFIEBOARD_VERSION == 3
const uint8_t fixture[482 * 1024] = { 7 };
#else
const uint8_t fixture[226 * 1024] = { 7 };
#endif
volatile uint8_t out;
void setup() { out = fixture[millis() % sizeof(fixture)] ^ EEPROM.read(0); }
void loop() {}
