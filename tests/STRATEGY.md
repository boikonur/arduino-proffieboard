# How we qualify a Proffieboard change

Start with the [case book](CASES.md). Use the [runner guide](README.md) to reproduce the automated portion. This plan covers the three boards exposed by this fork, the libraries Arduino actually links, and the host tools shipped with them. A clean build cannot establish that the board wakes, a card returns the right audio, or an upload reached the intended device.

## Which checks to run

| Change | First check | Before release on affected hardware |
| --- | --- | --- |
| Board menu, recipe, packaging or toolchain | PKG-01 through PKG-04, IMG-01, HOST-01 through HOST-03 | Install from the staged package on a clean host. Run HW-01 and HW-02. |
| Linker, vector, flash, startup or power | IMG-01 through IMG-03 | HW-01 and HW-03 on both MCU families, then each affected revision |
| Watchdog menu, loop, IWDG or LSI clock | PKG-01 through PKG-03, WDT-01 through WDT-03 | WDT-04 through WDT-07 and HW-02 on L433 and L452, including each supported PCB revision |
| SD, DOSFS, DMA, clocks or USB mass storage | SD-01 through SD-08, SD-10 through SD-12, SD-14, SD-15, SD-17 through SD-20, SD-22 through SD-31, PKG-02 | SD-09, SD-12, SD-13, SD-15, SD-16, SD-18, SD-20, SD-21, SD-23, SD-24, SD-26, SD-28, SD-29, SD-30, SD-31 and HW-04 at both V3 speeds. Repeat applicable cases on SPI boards |
| USB or serial | IO-01 through IO-03, IO-09, IO-10, IO-12 through IO-14, HOST-01 | HW-02 with each affected USB profile |
| Pin mapping, peripherals or Arduino libraries | IO-04 through IO-08, IO-11, IO-15, IMG-03, PKG-04 | HW-05 and affected bus checks with independent capture |
| Downstream application | PKG-02, IMG-01 | HW-04 with a board-specific bench configuration |

**Priority 0** covers wrong-target writes, image placement, boot failure, silent data loss and permanent stalls. Stop promotion on a failure. **Priority 1** covers functional regressions in supported configurations. Fix or record an explicit release decision with impact and workaround. Run the unmodified baseline and candidate with identical inputs. A known failure stays a failure until the same case passes on the candidate.

## Evidence and ownership

1. **Author** records the source revision, compiler, host, board and complete menu selection. For a driver change, build the affected MCUs directly from source. Run the smallest failing case before and after the patch.
2. **Reviewer** checks that the linked image contains the fix and tests the adjacent success and failure paths. Inspect the map, the first divergent byte or event, and the actual status. Verify that changing just the C source changes behavior and that reverting it restores the baseline (PKG-03).
3. **CI** runs on pushes and pull requests with read-only repository access. Windows and Linux build the platform and pinned consumer from source, inspect the firmware and record DFU hashes. A separate Linux job repeats the full matrix with the pinned audio and save integration. Compare Windows and Linux upstream reports with one another, then measure the integration against upstream Linux. Hosted launchers use a fake transfer program. The summary and scoped logs identify how far the run got. A partial matrix is incomplete.
4. **Bench operator** records the exact PCB revision, wiring, card, host and recovery method. Use an authorized spare board, disposable media and a known-good full image. Disconnect loads and other DFU targets. Stop on any identity or power uncertainty. Never upload the regression sketches. Hardware procedures are separate from CI.
5. **Maintainer** links each change to case IDs, before/after evidence and remaining risks. Require the complete CI matrix, affected manual cases, and board sign-off before promoting to a release. Keep changes on the development line until that evidence exists. Recheck upstream and pinned tools when preparing the next change, one dependency at a time.

## Test environments

| Target | Production path to exercise | Controls |
| --- | --- | --- |
| V1, L433CC | SPI SD, CDC, V1 pin routing | 256 KiB flash, 240 KiB with EEPROM, 64 KiB total RAM |
| V2, L433CC | SPI SD, CDC, V2 pin routing | Same memory limits, separate pin checks. Avoid sharing PB11 with optional Serial1 RX during SD use. |
| V3, L452RE | High-speed SDIO, CDC, V3 pin routing | Standard SDIO and saved legacy option, 496 KiB application ceiling, 160 KiB total RAM |
| Hosts | Windows, Linux x64 and macOS on Apple Silicon and Intel | Native launcher on each. Arduino upload/programmer recipes on Windows. Record [native Mac results](README.md#native-mac-checks) separately before release. Verify the Intel suffix tool on both Macs, including Rosetta on arm64. |

Use the [workflow](../.github/workflows/proffieboard.yml) for exact dependency revisions. Static RAM in the report excludes stack, heap and alignment gaps. Compare the flash payload without the 16-byte DFU suffix. Investigate size changes against a same-toolchain baseline, especially on L433.

## Watchdog scenarios

Follow [WDT-01 through WDT-07](CASES.md#watchdog-recovery) in order. Separate proof of
foreground progress from proof that the hardware can restart the board. The emulator
checks writes, flag ordering and control flow. Only a physical board can establish
whether the watchdog clock starts, when reset occurs and whether USB returns.

| Scenario | Control | Evidence required |
| --- | --- | --- |
| Startup and normal operation | Disabled, then each automatic timeout | Slow setup finishes. At the shortest timeout, a healthy loop runs for two or more intervals without losing uptime. |
| First boot from DFU versus a watchdog reboot | Record status before and after arming on both boots | A pending prescaler update at startup must clear. Verify the selected prescaler and reload after each boot. |
| Foreground stall | Repeat the same delay with servicing disabled and with explicit refreshes | Only an unrefreshed automatic watchdog should reset. Exercise the loop, serial callback and masked interrupts separately. |
| Manual ownership and failure | Enable manually in setup and later in the loop. Inject stuck update flags in simulation. | Automatic refresh must stop on takeover. The manual API must propagate errors and preserve the caller's interrupt mask. |
| Application and recovery | Repeat with representative media, USB activity and intended power modes | Record unexpected resets, validate normal boot and DFU entry, then verify the restored image and settings. |

Record command time, USB loss, reconnect time, reported uptime and reset cause separately.
USB loss is a host observation and includes detection latency. Use independent timing
capture for accuracy claims. A USB reconnect by itself cannot prove a watchdog reset.
Keep the before/after flash comparison and any discrepancy with the result.
See the [V3 bench record](WATCHDOG_V3.md) for a completed run and its limits.

## Record one result per case and configuration

Copy this entry into the review or lab notebook. Record **Pass**, **Fail**, **Blocked** or **Not run**. Use **Blocked** when a prerequisite is missing. Keep compile, register simulation, fake host and physical observations separate.

> Case and priority · date · operator and reviewer<br>
> Revision and baseline · host and tools · board and settings · fixture<br>
> Input and steps actually run · expected observation · actual observation<br>
> Result · evidence link or artifact name · defect and owner · cleanup and retest

For a failure, keep the minimal input, first bad address or event, return code and log. Remove personal paths, device serial numbers and private configurations before sharing. After a fix, repeat the failing case and its successful control, then the affected row above. A retry that happens to pass does not close an intermittent failure.
