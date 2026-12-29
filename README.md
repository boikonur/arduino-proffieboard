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

1. Open `ProffieOS.ino` and check your saber configuration.
2. Connect one board by USB. Select **Tools → Board** and **Tools → Port**.
3. On Windows V3, choose **Tools → Uploader → Proffie Fast**.
4. Click **Upload** and wait for the board to reconnect.

**V3 settings:** Serial · SDIO High Speed · 80 MHz · Half CPU Speed · Smallest Code

**Upload stalled?** Try **Proffie Default**, then **Original dfu-util 0.9**.
[USB setup and drivers](https://pod.hubbe.net/proffieboard-setup.html)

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
