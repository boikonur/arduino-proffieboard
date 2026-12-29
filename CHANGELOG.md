# Recent changes

## Unreleased

- **Firmware builds from source.** Arduino compiles the STM32 drivers, boot code and CMSIS-DSP with the sketch's compiler. [Editing a driver](TECHNICAL.md#editing-a-driver) no longer requires a separate library build.
- **Optional watchdog recovery on V1–V3.** [Tools → Watchdog](README.md#optional-watchdog) can restart a stalled sketch after 4, 8, 16 or 32 seconds. Automatic monitoring defaults to Disabled. Sketches can still manage their own watchdog.
- **Faster V3 uploads on Windows.** In one V3 test, [Proffie Fast](README.md#uploader-options) took 5 seconds, Proffie Default took 16 seconds and the original uploader took 58 seconds for the same firmware. These times exclude compilation.
- **Cleaner progress bars.** Erase and Download each fill a single line in the Windows upload console.
- **Clearer Tools menu.** Look for SD Card Interface, USB Functions and Peripheral Bus Speed.
- **Extra checks before flashing.** The uploader stops if the board reports conflicting flash details or the firmware has an invalid startup block.

[Back to the upload guide](README.md)
