/*
 * Copyright (c) 2016 Thomas Roell.  All rights reserved.
 * Copyright (c) 2019 Fredrik Hubinette.  All rights reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to
 * deal with the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
 * sell copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 *  1. Redistributions of source code must retain the above copyright notice,
 *     this list of conditions and the following disclaimers.
 *  2. Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimers in the
 *     documentation and/or other materials provided with the distribution.
 *  3. Neither the name of Thomas Roell, nor the names of its contributors
 *     may be used to endorse or promote products derived from this Software
 *     without specific prior written permission.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL THE
 * CONTRIBUTORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * WITH THE SOFTWARE.
 */

#ifndef _VARIANT_BUTTERFLY_STM32L433CC_
#define _VARIANT_BUTTERFLY_STM32L433CC_

// The definitions here needs a STM32L4 core >=1.6.6
#define ARDUINO_STM32L4_VARIANT_COMPLIANCE 10606

/*----------------------------------------------------------------------------
 *        Definitions
 *----------------------------------------------------------------------------*/

#define STM32L4_CONFIG_LSECLK             32768
#define STM32L4_CONFIG_HSECLK             0
#define STM32L4_CONFIG_SYSOPT             0
#define STM32L4_CONFIG_USB_VBUS           GPIO_PIN_PB2

#define STM32L4_CONFIG_DAP_SWCLK          GPIO_PIN_PB15
#define STM32L4_CONFIG_DAP_SWDIO          GPIO_PIN_PB8

#define USBCON

/** Master clock frequency */
#define VARIANT_MCK			  F_CPU

/*----------------------------------------------------------------------------
 *        Headers
 *----------------------------------------------------------------------------*/

#ifdef __cplusplus
#include "USBAPI.h"
#include "Uart.h"
#endif // __cplusplus

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*----------------------------------------------------------------------------
 *        Pins
 *----------------------------------------------------------------------------*/

// Number of pins defined in PinDescription array
#define PINS_COUNT           NUM_TOTAL_PINS
#define NUM_DIGITAL_PINS     NUM_TOTAL_PINS
#define NUM_TOTAL_PINS       (34u)
#define NUM_ANALOG_INPUTS    (6u)
#define NUM_ANALOG_OUTPUTS   (1u)

// No general-purpose Arduino pin for this signal. The wiring API ignores it.
#define PROFFIE_PIN_NONE     (255u)
// Pin 13 is AUX. The onboard status LED is PA15.
#define PIN_LED_13           PROFFIE_PIN_NONE
#define PIN_LED              (26u)
#define LED_BUILTIN          PIN_LED

/*
 * Analog pins
 */
#define PIN_A0               (14u)
#define PIN_A1               (1u)
#define PIN_A2               (16u)
#define PIN_A3               (17u)
#define PIN_A4               (6u)
#define PIN_A5               (10u)
#define PIN_DAC0             (6u)
#define PIN_DAC1             PROFFIE_PIN_NONE

static const uint8_t A0  = PIN_A0;
static const uint8_t A1  = PIN_A1;
static const uint8_t A2  = PIN_A2;
static const uint8_t A3  = PIN_A3;
static const uint8_t A4  = PIN_A4;
static const uint8_t A5  = PIN_A5;
static const uint8_t DAC0 = PIN_DAC0;
static const uint8_t DAC1 __attribute__((deprecated("Only DAC0 is routed"))) = PIN_DAC1;

// analogRead takes digital pin numbers. Convert analog indices explicitly.
static inline int analogInputToDigitalPin(unsigned int index)
{
    static const uint8_t pins[] = { PIN_A0, PIN_A1, PIN_A2, PIN_A3, PIN_A4, PIN_A5 };
    return index < NUM_ANALOG_INPUTS ? pins[index] : -1;
}
#define ADC_RESOLUTION		12
#define DAC_RESOLUTION		12

// BUTTON is the power button. ATN is the motion interrupt.

#define PIN_BUTTON           (11u)
static const uint8_t BUTTON = PIN_BUTTON;

#define PIN_ATN              (30u)
static const uint8_t ATN = PIN_ATN;

/*
 * Serial interfaces
 */

#define SERIAL_INTERFACES_COUNT 4

#define PIN_SERIAL1_RX       (4u)
#define PIN_SERIAL1_TX       (2u)

#define PIN_SERIAL2_RX       (9u)
#define PIN_SERIAL2_TX       (8u)

#define PIN_SERIAL3_RX       (16u)
#define PIN_SERIAL3_TX       (17u)

/*
 * SPI Interfaces
 */
#define SPI_INTERFACES_COUNT 3

#define PIN_SPI_MISO         (3u)
#define PIN_SPI_MOSI         (5u)
#define PIN_SPI_SCK          (7u)

#define PIN_SPI1_MISO        (10u)
#define PIN_SPI1_MOSI        (15u)
#define PIN_SPI1_SCK         (8u)

#define PIN_SPI2_MISO        (3u)
#define PIN_SPI2_MOSI        (5u)
#define PIN_SPI2_SCK         (7u)

// PA3 controls card power. The onboard slot has no SPI1 chip select.
#define PIN_SPI_SD_POWER    GPIO_PIN_PA3
  
static const uint8_t SS   = PROFFIE_PIN_NONE;
static const uint8_t MOSI = PIN_SPI_MOSI;
static const uint8_t MISO = PIN_SPI_MISO;
static const uint8_t SCK  = PIN_SPI_SCK;

/*
 * Wire Interfaces
 */
#define WIRE_INTERFACES_COUNT 2

#define PIN_WIRE_SDA         (18u)
#define PIN_WIRE_SCL         (19u)

#define PIN_WIRE1_SDA        (11u)
#define PIN_WIRE1_SCL        (13u)

static const uint8_t SDA = PIN_WIRE_SDA;
static const uint8_t SCL = PIN_WIRE_SCL;

/*
 * I2S Interfaces
 */
#define I2S_INTERFACES_COUNT 2

// The primary audio bus on PA8/PB9/PC3 has no Arduino pin numbers.
#define PIN_I2S_SCK          PROFFIE_PIN_NONE
#define PIN_I2S_FS           PROFFIE_PIN_NONE
#define PIN_I2S_SD           PROFFIE_PIN_NONE
#define PIN_I2S_MCK          (11u)

#define PIN_I2S1_SCK         (7u)
#define PIN_I2S1_FS          (6u)
#define PIN_I2S1_SD          (5u)
#define PIN_I2S1_MCK         (3u)


#define PWM_INSTANCE_COUNT   5

#ifdef __cplusplus
}
#endif

/*----------------------------------------------------------------------------
 *        Arduino objects - C++ only
 *----------------------------------------------------------------------------*/

#ifdef __cplusplus
extern CDC  Serial;
extern Uart Serial1;
extern Uart Serial2;
extern Uart Serial3;
#endif

// These serial port names are intended to allow libraries and architecture-neutral
// sketches to automatically default to the correct port name for a particular type
// of use.  For example, a GPS module would normally connect to SERIAL_PORT_HARDWARE_OPEN,
// the first hardware serial port whose RX/TX pins are not dedicated to another use.
//
// SERIAL_PORT_MONITOR        Port which normally prints to the Arduino Serial Monitor
//
// SERIAL_PORT_USBVIRTUAL     Port which is USB virtual serial
//
// SERIAL_PORT_LINUXBRIDGE    Port which connects to a Linux system via Bridge library
//
// SERIAL_PORT_HARDWARE       Hardware serial port, physical RX & TX pins.
//
// SERIAL_PORT_HARDWARE_OPEN  Hardware serial ports which are open for use.  Their RX & TX
//                            pins are NOT connected to anything by default.
#define SERIAL_PORT_USBVIRTUAL      Serial
#define SERIAL_PORT_MONITOR         Serial
#define SERIAL_PORT_HARDWARE1       Serial1
#define SERIAL_PORT_HARDWARE2       Serial2
#define SERIAL_PORT_HARDWARE3       Serial3
#define SERIAL_PORT_HARDWARE_OPEN1  Serial1
#define SERIAL_PORT_HARDWARE_OPEN2  Serial2
#define SERIAL_PORT_HARDWARE_OPEN3  Serial3

// Alias SerialUSB to Serial
#define SerialUSB SERIAL_PORT_USBVIRTUAL

#endif /* _VARIANT_BUTTERFLY_STM32L433CC_ */

