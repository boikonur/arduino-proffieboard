# Proffieboard regression suite

Start with the [strategy](STRATEGY.md) and [test cases](CASES.md). This guide covers the automated subset.

Use Python 3.11, Arduino CLI 1.2.0 with its built-in tools, and xPack Arm GCC 15.2.1-1.1. The [workflow](../.github/workflows/proffieboard.yml) pins the compiler downloads and both ProffieOS revisions. The additional Linux audio-sd job saves its own report for comparison with the upstream Linux job. Windows and Linux both compile firmware from source. Linux x64 needs the i386 loader for the bundled dfu-suffix tool. Open the Actions job summary for completed cases and download the board reports for logs, sizes and SHA-256 hashes of the complete DFU files. The reports exclude firmware.

```powershell
python -m pip install -r tests/requirements.txt
python tests/run.py --gcc C:\path\to\xpack-arm-none-eabi-gcc-15.2.1-1.1
```

Add `--proffieos C:\path\to\ProffieOS` for the application builds. Select `config/default_proffieboard_config.h` in a disposable copy of ProffieOS 8.10. Use `--cli` and `--config` for a non-default CLI executable or configuration. The runner creates a temporary sketchbook from this checkout. Results, maps, ELF files and logs go under `tests/.build` or the directory specified by `--out`.

**Do not upload the runner's regression sketches.** The runner uses compile-only tests and Unicorn to call ARM functions in simulated memory. The register model tests control flow and return values. It cannot verify flash programming voltages, timing, standby retention or electrical connections.

The [watchdog cases](CASES.md#watchdog-recovery) use two separate sketches. `Watchdog` is an emulator fixture. The runner builds six variants with C++ LTO disabled to preserve callable entry points. The C drivers still use LTO. The V3 consumer also builds with normal LTO and `watchdog=8s`. Only [WatchdogBench](bench/WatchdogBench/WatchdogBench.ino) is intended for the dedicated hardware procedure. It is excluded from the automated matrix.

## DFU launcher tests

Run `python tests/test_upload.py` for the Bash launchers on Linux or macOS. On Windows the same command also covers the batch entry point and PowerShell helper. It uses Git for Windows Bash and the .NET Framework C# compiler for a temporary fake executable. Add `--cli arduino-cli` on Windows to exercise both Arduino upload and programmer recipes. The isolated package uses the same temporary recorder for dfu-util.exe and proffie-dfu.exe and disables the serial reset. The Windows CLI checks exercise the default recipe on each board. Review the other V3 options and fallback separately in HOST-03. The tests check exact arguments, paths with spaces, delayed and absent devices, alternate interfaces, multiple matches, scan errors, transfer status and missing files.

The synthetic image has representative boot vectors and no executable payload. For the separate manual [HOST-01 checks](CASES.md#host-01--dfu-selection-and-status--p0--ci-and-review), use full images in the isolated fixture. The launcher checks the ROM listing, length and initial vectors. It cannot certify the entire file or distinguish V1 from V2. Rebuild older V3 images with the L452 boot stub. Check any unfamiliar ROM listing before changing the supported formats.

### Native Mac checks

Every ordinary push and pull request runs both Bash launchers against the recorder on Ubuntu. Linux also checks the executable bits and Intel Mach-O format of the bundled Mac tools. These checks cannot exercise Apple's Bash, macOS utilities or Rosetta.

The [Mac workflow](../.github/workflows/macos.yml) runs separately for changes to Mac tools, board and platform recipes, the launcher test or that workflow, and for `v*` tags. It checks Apple Silicon and Intel independently. Each Mac runs the packaged launchers and uses the real `dfu-suffix` to append a suffix to a temporary file. The test verifies the payload, device identifiers, signature and CRC. Only the Apple Silicon job tests Rosetta.

If GitHub cannot allocate a Mac, rerun the missing job from Actions or run the same checks from the revision on a Mac with Python 3.11. No board is needed.

```sh
git rev-parse HEAD
uname -sm
file tools/macosx/dfu-suffix
tools/macosx/dfu-suffix --version
python3 tests/test_upload.py
```

For a fresh Mac-only run on a fork where the default branch lacks the workflow, push the revision as a unique `macos-test/<name>` tag. The Actions **Run workflow** button requires the workflow on the default branch. Record the commit and host architecture with the result. A skipped or unassigned Mac job leaves native coverage outstanding.

## What the tests enforce

- Inspect the linker's actual boot object load and both vector tables. Check that the DFU contains the 1 KiB stub and that the IAP payload matches the rest. Validate both suffixes. Run the linked Thumb code with simulated clocks, RTC flags and ROM vectors. Verify the destination, stack, remap, vector base and clearing of the DFU request. RAM is left unmapped during these two handoffs to detect accidental stack writes before the application takes over.
- Reject precompiled objects and archives in firmware directories. Check the [CMSIS-DSP import](../system/CMSIS/README.md) and run a 16-point Q15 FFT on each board's linked code.
- Check the SD driver with six synthetic CMD6 responses, including a rejected switch with nonzero current. In the [SD Association physical layer specification, section 4.3.10](https://www.sdcard.org/cms/wp-content/themes/sdcard-org/dl.php?f=Part1_Physical_Layer_Simplified_Specification_Ver7.10.pdf#page=91), bits 511–496 report maximum current or power and bits 379–376 report the selected bus function.

- Check the SRAM2 origin and size in the linker map. Check allocated ELF sections for overlap, stack bounds and page alignment. Fill SRAM1 including the stack and require one additional byte to fail when retained data occupies SRAM2. Verify that an ordinary sketch can still use the contiguous alias.
- Link synthetic payloads with and without the EEPROM marker at the exact limit and one byte beyond. The last bytes come from a RAM initializer. Each deliberately oversized Arduino EEPROM sketch must fail with the reserved-flash diagnostic. Verify each successful DFU payload length against the linker and check its CRC.
- Exercise the compiled flash API with zero lengths, arithmetic wraparound, alignment errors, protected addresses, failed unlocks, controller errors and the last usable page. Verify that invalid requests never start a write and that the controller is locked after each attempted operation. Simulate an EEPROM initialization failure, retry, and read back the first and last byte.
- Check the first and last pin, out-of-range values, PWM timer indices, ADC inputs and key GPIO assignments. V3 also tests the legacy `sdspi` selection.

## Layout and compatibility

The [STM32L433](https://www.st.com/resource/en/datasheet/stm32l433cc.pdf) and [STM32L452](https://www.st.com/resource/en/datasheet/stm32l452re.pdf) expose SRAM2 at two addresses. The linker uses the contiguous view for ordinary sketches. When a dedicated SRAM2 section is present, general RAM ends at the physical SRAM1 boundary. The first SRAM2 pages hold the flash routines because startup write-protects whole 1 KiB pages starting at page zero.

| Board | Ordinary RAM | With dedicated SRAM2 sections | Firmware ceiling | With EEPROM |
|---|---:|---:|---:|---:|
| V1 and V2 | 64 KiB | 48 KiB general + 16 KiB dedicated | 256 KiB | 240 KiB |
| V3 | 160 KiB | 128 KiB general + 32 KiB dedicated | 496 KiB | 496 KiB |

V3 always reserves the final 16 KiB, matching the Arduino upload limit. V1 and V2 use the presence of the EEPROM backend's cache pointer in `.bss.eeprom` to reserve both banks. The public flash API only accesses complete pages after the image and below that reservation. Zero-length operations return false. EEPROM retains the existing AVR API. If initialization fails, reads return erased bytes and subsequent calls retry.

## Pin evidence

The assignments below were checked against MCU footprint pads and copper net names in the [V1.5](https://fredrik.hubbe.net/lightsaber/v4/board15.html), [V2.2](https://fredrik.hubbe.net/lightsaber/v5/board22.html) and [V3.9](https://fredrik.hubbe.net/lightsaber/v6/board.html) KiCad designs. These mappings may differ on other revisions or clones.

| Signal | V1 | V2 | V3 |
|---|---|---|---|
| Power button | 21 / PB6 | 21 / PB6 | 11 / PB14 |
| Motion interrupt | 39 / PC13 | 12 / PC13 | 30 / PC13 |
| SDA, SCL | 7 / PB9, 30 / PA9 | 7 / PB9, 25 / PA9 | 18 / PB7, 19 / PB8 |
| Main Serial3 RX, TX | 8 / PA15, 9 / PA2 | 8 / PA15, 9 / PA2 | 16 / PC0, 17 / PC1 |
| Status LED | unavailable | unavailable | 26 / PA15 |

- The numeric pin tables retain their original ordering. `BUTTON` denotes the power button and `ATN` denotes the motion interrupt. Pin 13 controls an external power channel on V1/V2 and AUX on V3. `LED_BUILTIN` is unavailable on V1/V2. Unsupported aliases use `PROFFIE_PIN_NONE` (255). Check for that value before using an alias in third-party code that indexes a pin table directly.
- `analogRead` takes a digital pin number on all Proffieboards. Use `A0` through `A5` or `analogInputToDigitalPin(index)` for numbered analog inputs. Review sketches that previously relied on implicit addition of 14. Only PA4 is routed as a DAC in these tables.
- On V2, PB11 is SD power and also the optional Serial1 RX route. Avoid enabling both. On V3, PA3 is SD power. The card socket uses PC8–PC12 and PD2. New selections default to high-speed SDIO. Explicit `sdmmc` and legacy `sdspi` choices retain standard-speed SDIO. SPI1 remains available separately.

Before deploying, validate cold boot, standby and wake, the onboard LED where present, buttons and motion I²C on the actual revision. Verify a 1200-baud reset, USB enumeration, DFU upload and recovery. Test SD mounting, sustained reads and USB mass storage with representative cards at both V3 speeds. Test persistence with disposable data and a purpose-built sketch after confirming the memory map for that build.
