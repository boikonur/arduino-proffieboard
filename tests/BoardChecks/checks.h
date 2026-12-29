#include <Arduino.h>
#include <arm_math.h>
#include <arm_const_structs.h>

// Link a transform, lookup tables and the assembly bit-reversal routine.
extern "C" __attribute__((used, noinline)) void probeFFT(q15_t *samples)
{
    arm_cfft_q15(&arm_cfft_sR_q15_len16, samples, 0, 1);
}

#if PROFFIEBOARD_VERSION == 1
static_assert(DOSFS_SDCARD == 1, "V1 SD bus");
static_assert(BUTTON == 21 && ATN == 39 && SDA == 7 && SCL == 30, "V1 controls");
static_assert(PIN_SERIAL2_RX == 31 && PIN_SERIAL2_TX == 30, "V1 UART");
#elif PROFFIEBOARD_VERSION == 2
static_assert(DOSFS_SDCARD == 1, "V2 SD bus");
static_assert(BUTTON == 21 && ATN == 12 && SDA == 7 && SCL == 25, "V2 controls");
static_assert(PIN_SERIAL2_RX == 26 && PIN_SERIAL2_TX == 25, "V2 UART");
#elif PROFFIEBOARD_VERSION == 3
#include <stm32l4_sdmmc.h>
#ifdef TEST_LEGACY_SDSPI
static_assert(DOSFS_SDCARD == 2, "V3 saved sdspi selection");
#else
static_assert(DOSFS_SDCARD == 3, "V3 default SD bus");
#endif
static_assert(BUTTON == 11 && ATN == 30 && SDA == 18 && SCL == 19, "V3 controls");
static_assert(LED_BUILTIN == 26 && DAC0 == 6, "V3 LED and DAC");
static_assert(PIN_SERIAL3_RX == 16 && PIN_SERIAL3_TX == 17, "V3 UART");
#else
#error Unknown board
#endif

static bool matchesPin(unsigned pin, GPIO_TypeDef *port, unsigned bit)
{
    return digitalPinToPort(pin) == port && digitalPinToBitMask(pin) == (1u << bit);
}

// Called directly by the emulator with synthetic register values.
extern "C" __attribute__((used, noinline)) uint8_t probeEeprom(unsigned int index, int value)
{
    uint8_t *address = reinterpret_cast<uint8_t *>(index);
    if (value >= 0) eeprom_write_byte(address, value);
    return eeprom_read_byte(address);
}

extern "C" __attribute__((used, noinline)) bool probeAliases()
{
    if (!matchesPin(ATN, GPIOC, 13) || !matchesPin(DAC0, GPIOA, 4)) return false;
#if PROFFIEBOARD_VERSION == 3
    if (!matchesPin(BUTTON, GPIOB, 14) || !matchesPin(LED_BUILTIN, GPIOA, 15) ||
        !matchesPin(SDA, GPIOB, 7) || !matchesPin(SCL, GPIOB, 8) ||
        !matchesPin(PIN_SERIAL3_RX, GPIOC, 0) || !matchesPin(PIN_SERIAL3_TX, GPIOC, 1) ||
        !matchesPin(MOSI, GPIOB, 5) || !matchesPin(MISO, GPIOB, 4) || !matchesPin(SCK, GPIOB, 3))
        return false;
#else
    if (!matchesPin(BUTTON, GPIOB, 6) || !matchesPin(SS, GPIOB, 14) ||
        !matchesPin(SDA, GPIOB, 9) || !matchesPin(SCL, GPIOA, 9) ||
        !matchesPin(PIN_SERIAL3_RX, GPIOA, 15) || !matchesPin(PIN_SERIAL3_TX, GPIOA, 2) ||
        !matchesPin(PIN_I2S_SCK, GPIOB, 13) || !matchesPin(PIN_I2S_FS, GPIOB, 12) ||
        !matchesPin(PIN_I2S_SD, GPIOA, 10) || digitalPinToPort(LED_BUILTIN)) return false;
#endif
    const uint8_t inputs[] = { A0, A1, A2, A3, A4, A5 };
    for (unsigned int i = 0; i < NUM_ANALOG_INPUTS; ++i) {
        int pin = analogInputToDigitalPin(i);
        if ((unsigned int)pin >= NUM_TOTAL_PINS || inputs[i] != pin ||
            !(g_APinDescription[pin].attr & PIN_ATTR_ADC) ||
            g_APinDescription[pin].adc_input == ADC_INPUT_NONE) return false;
    }
    for (unsigned int pin = 0; pin < NUM_TOTAL_PINS; ++pin) {
        if (digitalPinHasPWM(pin) && (g_APinDescription[pin].pwm_instance >= PWM_INSTANCE_COUNT ||
                                     g_APinDescription[pin].pwm_channel > PWM_CHANNEL_4)) return false;
    }
    return analogInputToDigitalPin(NUM_ANALOG_INPUTS) == -1 &&
           (g_APinDescription[DAC0].attr & PIN_ATTR_DAC) &&
           (g_APinDescription[BUTTON].attr & PIN_ATTR_EXTI) &&
           (g_APinDescription[ATN].attr & PIN_ATTR_EXTI);
}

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
