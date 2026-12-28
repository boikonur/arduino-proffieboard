#include <Arduino.h>

#if PROFFIEBOARD_VERSION == 1
static_assert(BUTTON == 21 && ATN == 39 && SDA == 7 && SCL == 30, "V1 controls");
static_assert(PIN_SERIAL2_RX == 31 && PIN_SERIAL2_TX == 30, "V1 UART");
#elif PROFFIEBOARD_VERSION == 2
static_assert(BUTTON == 21 && ATN == 12 && SDA == 7 && SCL == 25, "V2 controls");
static_assert(PIN_SERIAL2_RX == 26 && PIN_SERIAL2_TX == 25, "V2 UART");
#elif PROFFIEBOARD_VERSION == 3
static_assert(BUTTON == 11 && ATN == 30 && SDA == 18 && SCL == 19, "V3 controls");
static_assert(LED_BUILTIN == 26 && DAC0 == 6, "V3 LED and DAC");
static_assert(PIN_SERIAL3_RX == 16 && PIN_SERIAL3_TX == 17, "V3 UART");
#else
#error Unknown board
#endif

// Called directly by the emulator with synthetic register values.
extern "C" __attribute__((used, noinline)) bool probeFlash(
    uint32_t address, uint32_t count, const void *data, bool program)
{
    return program ? STM32.flashProgram(address, data, count) : STM32.flashErase(address, count);
}

extern "C" __attribute__((used, noinline)) uint32_t probePin(uint32_t pin)
{
    if (pin >= NUM_TOTAL_PINS) {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, HIGH);
        attachInterrupt(pin, nullptr, RISING);
        detachInterrupt(pin);
        analogWrite(pin, 1);
        analogWriteRange(pin, 1);
        analogWriteFrequency(pin, 1);
        return digitalRead(pin) | analogRead(pin) | digitalPinToBitMask(pin) |
               digitalPinHasPWM(pin) | (digitalPinToPort(pin) != nullptr);
    }
    return digitalPinToBitMask(pin);
}
