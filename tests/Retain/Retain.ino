// Isolate the retained-data path without bringing in EEPROM or flash routines.
retained volatile uint32_t counter = 7;

void setup() { ++counter; }
void loop() {}
