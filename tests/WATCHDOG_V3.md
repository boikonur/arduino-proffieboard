# Watchdog recovery on one Proffieboard V3

Tested 29 December 2026 on Windows with Arduino CLI 1.2.0 and xPack Arm GCC 15.2.1-1.1. The driver is at `e5f42b9` and the final [bench sketch](bench/WatchdogBench/WatchdogBench.ino) at `b058a7c`. See [WDT-01 through WDT-07](CASES.md#watchdog-recovery) for the procedure.

## Physical results

One STM32L452RE board ran the dedicated bench firmware with USB Serial, no SD, 80 MHz CPU, half-speed peripheral buses and size optimization. The application version, cached V3 build, ROM layout, USB identity and two matching 512 KiB reads established the target and recovery image. The test did not drive blade or audio outputs.

Each enabled build completed a deliberate setup delay longer than the selected timeout. Command `L` then blocked the main loop. Each reboot produced a new uptime, cause 3 and the expected registers. Times below measure the interval from the host command to USB loss. They include host detection latency. The bench sketch repeats its slow setup before answering after each reboot.

| Selection | Prescaler | Reload | Host observation | Outcome |
| --- | ---: | ---: | --- | --- |
| Disabled | 0 | 4095 | Loop returned after 8.016 s | Uptime continued |
| 4 s | 3 | 3999 | USB loss at 4.000 s | Watchdog reset |
| 8 s | 4 | 3999 | USB loss at 8.016 s | Watchdog reset |
| 16 s | 5 | 3999 | USB loss at 16.016 s | Watchdog reset |
| 32 s | 6 | 3999 | USB loss at 32.062 s | Watchdog reset |

With the 4-second selection, a healthy loop ran for over 9 seconds between status samples. An 8.016-second blocking operation with explicit refreshes completed normally. A stalled serial callback and a busy wait with interrupts masked each triggered USB loss after 4.015 seconds. Manual enable returned 0 and took over from the automatic loop. With no manual refresh, USB dropped after 2.031 seconds even though the loop kept running. Each reset reported cause 3 and restored the 4-second configuration.

## Restoration

The board accepted the 1200-baud DFU request after the tests. The original 211,904-byte firmware was restored, and all 524,288 bytes of the subsequent read matched both independent pre-test reads, including the reserved pages. After the restore and again after leaving DFU, the original build, preset, font directories, volume, clash threshold and blade-off state matched the baseline. Private flash images and serial identifiers are excluded from this record.

## What changed during testing

An early build waited for pending register updates before starting the watchdog. The V3 kept its default prescaler and reload, a manual enable returned −1, and an 8-second stall returned normally with 4 seconds selected. The corrected driver starts the clock before polling. The board reported initial status 1 (PVU) after DFU and 0 after configuration. The emulator now checks the start key before the first status read. The same loop stall then produced a watchdog reset.

The host initially tried to change serial settings while interrupts were masked. The repeat set the read timeout before issuing the command. A 64-byte status reply was also delayed on this host. The final bench sketch uses a shorter field name. No production USB behavior was changed for the test.

## Offline coverage and limits

The Windows matrix produced 25 valid images and all three required flash-overlap rejections. Six linked ARM fixtures exercised the driver, foreground loop and serial callback in Unicorn. All 33 simulated launcher and upload cases passed. The standard V3 ProffieOS 8.10 sample used 238,672 bytes with automatic servicing off and 238,816 bytes with 8 seconds selected. Static RAM was 29,624 bytes for both builds. Compared with the development package, only the watchdog and system objects changed in each 54-member library.

Physical coverage is limited to this V3. V1 and V2 have build and emulation coverage. The hardware run did not qualify real ProffieOS workloads with the watchdog enabled, long low-power modes, SD writes or oscillator accuracy.
