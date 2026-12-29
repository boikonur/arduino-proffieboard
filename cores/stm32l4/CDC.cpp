/*
 * Copyright (c) 2016-2017 Thomas Roell.  All rights reserved.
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

#include "Arduino.h"
#include "stm32l4_wiring_private.h"
#include "USBAPI.h"

#if defined(USBCON)

#define CDC_TX_PACKET_SIZE  128
#define CDC_TX_PACKET_SMALL 64

// Don't allow blocking when serial is not connected.
#define SHOULD_BLOCK() (_blocking && __get_IPSR() == 0 && this->operator bool())

// Serialize ring mutations and endpoint submission with SOF, completion and
// reset. Never wait for USB or run a sketch callback with this guard held.
namespace {
class CDCGuard {
    uint32_t primask;
public:
    CDCGuard() : primask(__get_PRIMASK()) { __disable_irq(); }
    ~CDCGuard() { __set_PRIMASK(primask); }
};
}

extern int (*stm32l4_stdio_put)(char, FILE*);

static int serialusb_stdio_put(char data, FILE *fp)
{
    return Serial.write(&data, 1);
}

CDC::CDC(bool serialEvent)
{
    _blocking = true;
    _tx_session = 0;

    _tx_read = 0;
    _tx_write = 0;
    _tx_count = 0;
    _tx_size = 0;

    _tx_data2 = NULL;
    _tx_size2 = 0;

    _tx_timeout = 0;
  
    _completionCallback = NULL;
    _receiveCallback = NULL;

    stm32l4_usbd_cdc_create(&_usbd_cdc);

    if (serialEvent) {
	serialEventCallback = serialEventDispatch;
    }
}

WEBUSB::WEBUSB()
{
    _blocking = true;
    _tx_session = 0;

    _tx_read = 0;
    _tx_write = 0;
    _tx_count = 0;
    _tx_size = 0;

    _tx_data2 = NULL;
    _tx_size2 = 0;

    _tx_timeout = 0;
  
    _completionCallback = NULL;
    _receiveCallback = NULL;

    stm32l4_usbd_cdc_create_webusb(&_usbd_cdc);
}

void CDC_BASE::begin(unsigned long baudrate)
{
    begin(baudrate, (uint8_t)SERIAL_8N1);
}

void CDC_BASE::begin(unsigned long baudrate, uint16_t config)
{
    /* If USBD_CDC has already been enabled/initialized by STDIO, just add the notify.
     */
    if (_usbd_cdc.state == USBD_CDC_STATE_INIT) {
        CDCGuard guard;
        stm32l4_usbd_cdc_enable(&_usbd_cdc, &_rx_data[0], sizeof(_rx_data), 0, CDC_BASE::_event_callback, (void*)this, (USBD_CDC_EVENT_RESET | USBD_CDC_EVENT_SOF | USBD_CDC_EVENT_RECEIVE | USBD_CDC_EVENT_TRANSMIT));

	if (stm32l4_stdio_put == NULL) {
	    stm32l4_stdio_put = serialusb_stdio_put;
	}
    } else {
	flush();

	CDCGuard guard;
	stm32l4_usbd_cdc_notify(&_usbd_cdc, CDC_BASE::_event_callback, (void*)this, (USBD_CDC_EVENT_RESET | USBD_CDC_EVENT_SOF | USBD_CDC_EVENT_RECEIVE | USBD_CDC_EVENT_TRANSMIT));
    }
}

void CDC_BASE::end()
{
    flush();

    if (stm32l4_stdio_put == serialusb_stdio_put) {
	stm32l4_stdio_put = NULL;
    }

    Completion release;
    {
        CDCGuard guard;
        stm32l4_usbd_cdc_disable(&_usbd_cdc);
        ++_tx_session;
        release = clearTransmit();
    }
    releaseBuffer(release);
}

int CDC_BASE::available()
{
    return stm32l4_usbd_cdc_count(&_usbd_cdc);
}

int CDC_BASE::availableForWrite(void)
{
    // A transfer staged before end() may still be owned by the HAL.
    if ((_usbd_cdc.state != USBD_CDC_STATE_READY) || _tx_size2 ||
        (!_tx_size && !stm32l4_usbd_cdc_done(&_usbd_cdc))) {
        return 0;
    }

    return CDC_TX_BUFFER_SIZE - _tx_count;
}

int CDC_BASE::peek()
{
    CDCGuard guard;
    return stm32l4_usbd_cdc_peek(&_usbd_cdc);
}

int CDC_BASE::read()
{
    uint8_t data;

    return read(&data, 1) ? data : -1;
}

size_t CDC_BASE::read(uint8_t *buffer, size_t size)
{
    // A reset may clear the RX indices and count between copy and consume.
    CDCGuard guard;
    return stm32l4_usbd_cdc_receive(&_usbd_cdc, buffer, size > sizeof(_rx_data) ? sizeof(_rx_data) : size);
}

void CDC_BASE::flush()
{
    const uint8_t session = _tx_session;
    const bool poll = armv7m_core_priority() <= STM32L4_USB_IRQ_PRIORITY;

    // The host can stop reading on suspend, reset or a falling DTR edge.
    while ((session == _tx_session) && stm32l4_usbd_cdc_can_flush(&_usbd_cdc) && !done()) {
	if (poll) {
	    stm32l4_usbd_cdc_poll(&_usbd_cdc);
	} else {
	    armv7m_core_yield();
	}
    }
}

size_t CDC_BASE::write(const uint8_t data)
{
    return write(&data, 1);
}

size_t CDC_BASE::write(const uint8_t *buffer, size_t size)
{
    const uint8_t session = _tx_session;
    size_t count = 0;

    while (count < size) {
        {
            CDCGuard guard;
            if ((_usbd_cdc.state != USBD_CDC_STATE_READY) || (session != _tx_session)) {
                break;
            }

            size_t space = availableForWrite();
            if (space) {
                unsigned int offset = _tx_write;
                if (space > CDC_TX_BUFFER_SIZE - offset) {
                    space = CDC_TX_BUFFER_SIZE - offset;
                }
                if (space > size - count) {
                    space = size - count;
                }

                memcpy(&_tx_data[offset], &buffer[count], space);
                _tx_write = (offset + space) & (CDC_TX_BUFFER_SIZE - 1);
                _tx_count += space;

                if (!_tx_size && (_tx_count >= CDC_TX_PACKET_SMALL) && !startTransmit()) {
                    clearTransmit();
                    break;
                }
                count += space;
                continue;
            }
        }

        if (!SHOULD_BLOCK()) {
            break;
        }
        armv7m_core_yield();
    }

    return count;
}

bool CDC_BASE::write(const uint8_t *buffer, size_t size, void(*callback)(void))
{
    CDCGuard guard;
    if ((_usbd_cdc.state != USBD_CDC_STATE_READY) || !buffer || !size || _tx_size2) {
        return false;
    }

    _completionCallback = callback;
    _tx_data2 = buffer;
    _tx_size2 = size;

    // Drain even a short packet already in the ring before the borrowed data.
    if (!_tx_size && (!stm32l4_usbd_cdc_done(&_usbd_cdc) || !startTransmit())) {
        _completionCallback = NULL;
        _tx_data2 = NULL;
        _tx_size2 = 0;
        return false;
    }

    return true;
}

// Called with CDCGuard held. A nonempty ring takes precedence over an
// asynchronous write. While that write is outstanding no new bytes can enter
// the ring, so its storage can stage chunks without allocating a second FIFO.
// Even if end() runs while suspended the HAL never reads the caller's buffer.
bool CDC_BASE::startTransmit()
{
    unsigned int offset = 0;
    unsigned int size;

    if (_tx_count) {
        offset = _tx_read;
        size = _tx_count;
        if (size > CDC_TX_BUFFER_SIZE - offset) {
            size = CDC_TX_BUFFER_SIZE - offset;
        }
    } else {
        size = _tx_size2;
    }
    if (size > CDC_TX_PACKET_SIZE) {
        size = CDC_TX_PACKET_SIZE;
    }
    if (!_tx_count) {
        memcpy(_tx_data, _tx_data2, size);
    }
    if (!stm32l4_usbd_cdc_transmit(&_usbd_cdc, &_tx_data[offset], size)) {
        return false;
    }

    _tx_size = size;
    _tx_timeout = 0;
    return true;
}

CDC_BASE::Completion CDC_BASE::clearTransmit()
{
    Completion release = _completionCallback;
    _tx_count = 0;
    _tx_read = _tx_write;
    _tx_timeout = 0;
    _tx_zlp = false;
    _tx_size = 0;
    _tx_size2 = 0;
    _tx_data2 = NULL;
    _completionCallback = NULL;
    return release;
}

void CDC_BASE::releaseBuffer(Completion callback)
{
    if (callback && !armv7m_pendsv_enqueue((armv7m_pendsv_routine_t)callback, NULL, 0)) {
        // No subsequent SOF is guaranteed after disconnect. All ownership
        // has been cleared so even a reentrant callback sees an idle queue.
        callback();
    }
}

bool CDC_BASE::done()
{
    if (_tx_count) {
	return false;
    }

    if (_tx_size2) {
	return false;
    }

    if (!stm32l4_usbd_cdc_done(&_usbd_cdc)) {
	return false;
    }

    return true;
}

void CDC_BASE::onReceive(void(*callback)(void))
{
    _receiveCallback = callback;
}

void CDC_BASE::blockOnOverrun(bool block)
{
    _blocking = block;
}

void CDC_BASE::EventCallback(uint32_t events)
{
    if ((events & USBD_CDC_EVENT_RECEIVE) && _receiveCallback) {
        armv7m_pendsv_enqueue((armv7m_pendsv_routine_t)_receiveCallback, NULL, 0);
    }

    Completion release = NULL;
    {
        CDCGuard guard;
        if (events & USBD_CDC_EVENT_RESET) {
            ++_tx_session;
            release = clearTransmit();
        } else if ((events & USBD_CDC_EVENT_TRANSMIT) && _tx_size) {
            // A full final packet leaves a larger CDC host read pending.
            // Keep the final chunk accounted for until the terminating
            // zero-length packet completes. New writes can queue behind it.
            const bool last = (_tx_count + _tx_size2 == _tx_size);
            if (!_tx_zlp && last && this == &Serial &&
                (_tx_size % USBD_CDC_DATA_MAX_PACKET_SIZE == 0) &&
                stm32l4_usbd_cdc_transmit(&_usbd_cdc, _tx_data, 0)) {
                _tx_zlp = true;
                return;
            }
            _tx_zlp = false;
            if (_tx_count) {
                _tx_read = (_tx_read + _tx_size) & (CDC_TX_BUFFER_SIZE - 1);
                _tx_count -= _tx_size;
            } else {
                _tx_data2 += _tx_size;
                _tx_size2 -= _tx_size;
            }
            _tx_size = 0;

            if ((!_tx_count && !_tx_size2) || !startTransmit()) {
                release = clearTransmit();
            }
        } else if ((events & USBD_CDC_EVENT_SOF) && _tx_count && !_tx_size) {
            // Coalesce short writes for up to eight frames.
            if ((++_tx_timeout >= 8) && !startTransmit()) {
                release = clearTransmit();
            }
        }
    }
    releaseBuffer(release);
}

void CDC_BASE::_event_callback(void *context, uint32_t events)
{
    static_cast<CDC_BASE*>(context)->EventCallback(events);
}

CDC_BASE::operator bool()
{
    return (_usbd_cdc.state == USBD_CDC_STATE_READY) && (stm32l4_usbd_cdc_info(&_usbd_cdc)->lineState & 1);
}

unsigned long CDC_BASE::baud()
{
    return stm32l4_usbd_cdc_info(&_usbd_cdc)->dwDTERate;
}

uint8_t CDC_BASE::stopbits()
{
    return stm32l4_usbd_cdc_info(&_usbd_cdc)->bCharFormat;
}

uint8_t CDC_BASE::paritytype()
{
    return stm32l4_usbd_cdc_info(&_usbd_cdc)->bParityType;
}

uint8_t CDC_BASE::numbits()
{
    return stm32l4_usbd_cdc_info(&_usbd_cdc)->bDataBits;
}

bool CDC_BASE::dtr()
{
    return stm32l4_usbd_cdc_info(&_usbd_cdc)->lineState & 1;
}

bool CDC_BASE::rts() 
{
    return stm32l4_usbd_cdc_info(&_usbd_cdc)->lineState & 2;
}

extern void serialEvent() __attribute__((weak));

bool Serial_empty() { return !Serial.available(); }

CDC Serial((serialEvent != NULL));

#ifdef USB_CLASS_WEBUSB
WEBUSB WebUSBSerial;
#endif

#endif /* USBCON */

