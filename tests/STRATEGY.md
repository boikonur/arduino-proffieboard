# How we qualify a Proffieboard change

Start with the [case book](CASES.md). Use the [runner guide](README.md) to reproduce the automated portion. This plan covers the three boards exposed by this fork, the libraries Arduino actually links, and the host tools shipped with them. A clean build cannot establish that the board wakes, a card returns the right audio, or an upload reached the intended device.

## Which checks to run

| Change | First check | Before release on affected hardware |
| --- | --- | --- |
| Board menu, recipe, packaging or toolchain | PKG-01 through PKG-04, IMG-01, HOST-01 through HOST-03 | Install from the staged package on a clean host. Run HW-01 and HW-02. |
| Linker, vector, flash, startup or power | IMG-01 through IMG-03 | HW-01 and HW-03 on both MCU families, then each affected revision |
| SD, DOSFS, DMA, clocks or USB mass storage | SD-01 through SD-04, PKG-02 | HW-04 on both V3 speeds and the SPI boards |
| USB or serial | IO-01 through IO-03, IO-09, IO-10, IO-12 through IO-14, HOST-01 | HW-02 with each affected USB profile |
| Pin mapping, peripherals or Arduino libraries | IO-04 through IO-08, IO-11, IO-15, IMG-03, PKG-04 | HW-05 and affected bus checks with independent capture |
| Downstream application | PKG-02, IMG-01 | HW-04 with a board-specific bench configuration |

**Priority 0** covers wrong-target writes, image placement, boot failure, silent data loss and permanent stalls. Stop promotion on a failure. **Priority 1** covers functional regressions in supported configurations. Fix or record an explicit release decision with impact and workaround. Run the unmodified baseline and candidate with identical inputs. A known failure stays a failure until the same case passes on the candidate.

## Evidence and ownership

1. **Author** records the source revision, compiler, host, board and complete menu selection. For a driver change, rebuild both affected archives and inspect the changed members. Run the smallest failing case before and after the patch.
2. **Reviewer** checks that the linked image contains the fix and tests the adjacent success and failure paths. Inspect the map, the first divergent byte or event, and the actual status. Check that rollback restores source and archives together.
3. **CI** runs on pushes and pull requests with read-only repository access. Windows uses the shipped archives. Linux rebuilds from source. Both build the pinned consumer and inspect the firmware. Hosted launchers use a fake transfer program. The summary and scoped logs identify how far the run got. A partial matrix is incomplete.
4. **Bench operator** records the exact PCB revision, wiring, card, host and recovery method. Use an authorized spare board, disposable media and a known-good full image. Disconnect loads and other DFU targets. Stop on any identity or power uncertainty. Never upload the regression sketches. Hardware procedures are separate from CI.
5. **Maintainer** links each change to case IDs, before/after evidence and remaining risks. Require the complete CI matrix, affected manual cases, and board sign-off before promoting to a release. Keep changes on the development line until that evidence exists. Recheck upstream and pinned tools when preparing the next change, one dependency at a time.

## Test environments

| Target | Production path to exercise | Controls |
| --- | --- | --- |
| V1, L433CC | SPI SD, CDC, V1 pin routing | 256 KiB flash, 240 KiB with EEPROM, 64 KiB total RAM |
| V2, L433CC | SPI SD, CDC, V2 pin routing | Same memory limits, separate pin checks. Avoid sharing PB11 with optional Serial1 RX during SD use. |
| V3, L452RE | High-speed SDIO, CDC, V3 pin routing | Standard SDIO and saved legacy option, 496 KiB application ceiling, 160 KiB total RAM |
| Hosts | Windows, Linux x64 and Intel macOS | Native launcher on each. Arduino upload/programmer recipes on Windows. Record architecture when checking bundled executables. |

Use the [workflow](../.github/workflows/proffieboard.yml) for exact dependency revisions. Static RAM in the report excludes stack, heap and alignment gaps. Compare the flash payload without the 16-byte DFU suffix. Investigate size changes against a same-toolchain baseline, especially on L433.

## Record one result per case and configuration

Copy this entry into the review or lab notebook. Record **Pass**, **Fail**, **Blocked** or **Not run**. Use **Blocked** when a prerequisite is missing. Keep compile, register simulation, fake host and physical observations separate.

> Case and priority · date · operator and reviewer<br>
> Revision and baseline · host and tools · board and settings · fixture<br>
> Input and steps actually run · expected observation · actual observation<br>
> Result · evidence link or artifact name · defect and owner · cleanup and retest

For a failure, keep the minimal input, first bad address or event, return code and log. Remove personal paths, device serial numbers and private configurations before sharing. After a fix, repeat the failing case and its successful control, then the affected row above. A retry that happens to pass does not close an intermittent failure.
