# Arduino core for [Proffieboard](https://fredrik.hubbe.net/lightsaber/v6/)

This fork supports three boards. The Arduino board IDs and `PROFFIEBOARD_VERSION` values are unchanged.

| Board | Arduino board ID | MCU | SD card setting for ProffieOS |
| --- | --- | --- | --- |
| Proffieboard V1 | `Proffieboard-L433CC` | STM32L433CC | SPI |
| Proffieboard V2 | `ProffieboardV2-L433CC` | STM32L433CC | SPI |
| Proffieboard V3 | `ProffieboardV3-L452RE` | STM32L452RE | SDIO High Speed (`dosfs=sdmmc1`) |

Sketches can use `PROFFIEBOARD_VERSION` (1, 2 or 3) or the board-specific
`ARDUINO_PROFFIEBOARD_V1`, `ARDUINO_PROFFIEBOARD_V2` and `ARDUINO_PROFFIEBOARD_V3` macros.

The Windows x64 [proffie-dfu.exe](tools/windows/proffie-dfu.exe) is built from
[dfu-util f9a537c](https://sourceforge.net/p/dfu-util/dfu-util/ci/f9a537c93935d9d536b5ea29b54a226160b2b111/tree/)
with [libusb 1.0.29](https://github.com/libusb/libusb/tree/v1.0.29).

## Using this fork

1. Place this checkout under `hardware/profezzorn/stm32l4` in your Arduino sketchbook.
2. Use the xPack Arm GCC 15.2.1 toolchain with the bundled LTO libraries.
3. Restart the Arduino IDE and select your board. The SD settings in the table are the defaults for new selections.

On V3 the driver requests high speed and checks the card's CMD6 response before
switching to 48 MHz. Select SDIO Default Speed (`dosfs=sdmmc`) to keep the clock
at 24 MHz. The saved `sdspi` option also uses standard-speed SDIO on V3.

## 🚀 Upload ProffieOS from Arduino IDE

1. Open `ProffieOS.ino` and check that your configuration matches the physical board.
2. Connect the board with a USB data cable. Under **Tools → Board**, select your Proffieboard version from this fork. Under **Tools → Port**, select its serial port.
3. On Windows with V3, choose **Tools → Uploader → Proffie Fast**. If the menu is missing, click **Tools → Reload Board Data** and reselect the board from this fork.
4. Click **Upload**. Watch **Erase** and **Download** fill one line each. Wait for Arduino to report success and the board to reconnect.

### ⚡ Which uploader should I choose?

| Windows V3 option | When to use it | Flash time |
| --- | --- | ---: |
| **Proffie Fast** (default) | Everyday uploads. Uses USB retries instead of timed waits. | 5.33 s |
| **Proffie Default** | Try this if Fast stalls. Honors erase and write delays while busy. | 16.44 s |
| **Original dfu-util 0.9** | Restore the previous upload behavior. | 58.15 s |

One V3 running the same 211,688-byte image, timed separately from compilation and verification.
Both new modes passed a full 512 KiB readback comparison. V1, V2, Linux and macOS keep their existing uploaders.
If `proffie-dfu.exe` is missing, Windows uses the original tool. After a failed transfer, select the fallback and upload again.

### 🛠️ V3 settings for a typical ProffieOS build

| Tools menu | Selection | Purpose |
| --- | --- | --- |
| SD Card Interface | SDIO High Speed | Read sound fonts from the SD card. |
| Compiler Optimization | Smallest Code | Save flash space for styles and presets. |
| CPU Speed | 80 MHz | Set the processor clock. |
| Peripheral Bus Speed | Half CPU Speed | Run the peripheral buses at 40 MHz with an 80 MHz CPU. |
| USB Functions | Serial | Enable Serial Monitor and automatic bootloader entry. |

### USB setup and troubleshooting

Connect only the intended STM32 board in DFU mode. Other STM32 products share
the USB ID `0483:df11`. The uploader cannot identify the physical board from that
ID alone. It checks immediately and then once per second for up to ten retries.
If it times out, check the USB connection, DFU driver or permissions, and boot
mode. A 1200-baud reset requires a running sketch with USB serial enabled.

Use the full `.dfu` image for a USB DFU upload. The `.iap` file omits the first
1 KiB containing the reset stub. An application-only update cannot replace that
stub. A completed progress bar shows bytes transferred. Check the final exit
status for errors.

See the [ProffieOS setup guide](https://pod.hubbe.net/proffieboard-setup.html) for USB and driver setup.
The bundled [Linux rules](drivers/linux/49-proffieboard.rules) and
[Windows serial driver definition](drivers/windows/proffieboard-cdc-acm.inf) cover all three boards.

## Rebuilding the system libraries

Arduino links the prebuilt libraries in `system/STM32L4xx/Lib`. After editing the system sources,
run the following commands from the repository root with GNU Make and the matching toolchain.

```sh
make -C system/STM32L4xx/Source clean
make -C system/STM32L4xx/Source TOOLS=/path/to/xpack-arm-none-eabi-gcc-15.2.1-1.1 install
```

V1 and V2 share the STM32L433 library. V3 uses the STM32L452 library.

## Testing and maintenance

Use the [test strategy](tests/STRATEGY.md) to select checks and the [test cases](tests/CASES.md)
for procedures and expected results. The [runner guide](tests/README.md) explains how to
build and inspect images without uploading them. See the [maintenance review](MAINTENANCE.md) for
the verified fixes, release blockers and next investigations.

## Credits

Based on [Arduino Proffieboard](https://github.com/profezzorn/arduino-proffieboard)
and the [Arduino STM32L4 core](https://github.com/GrumpyOldPizza/arduino-STM32L4).
