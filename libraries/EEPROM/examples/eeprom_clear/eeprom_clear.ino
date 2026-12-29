/*
 * EEPROM Clear
 *
 * Sets all of the bytes of the EEPROM to 0.
 * Please see eeprom_iteration for a more in depth
 * look at how to traverse the EEPROM.
 *
 * This example code is in the public domain.
 */

#include <EEPROM.h>

void setup() {
  // This erases the emulated EEPROM. Use only a disposable test board.
  // Pin 13 is a power channel on V1/V2 and the AUX button on V3.
#if LED_BUILTIN != PROFFIE_PIN_NONE
  pinMode(LED_BUILTIN, OUTPUT);
#endif

  for (int i = 0 ; i < EEPROM.length() ; i++) {
    EEPROM.write(i, 0);
  }

#if LED_BUILTIN != PROFFIE_PIN_NONE
  digitalWrite(LED_BUILTIN, HIGH);
#endif
}

void loop() {
  /** Empty loop. **/
}
