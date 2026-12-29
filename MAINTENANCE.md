# Proffieboard maintenance review

**Development candidate.** The offline checks support testing on an approved bench. Hardware qualification is open. Do not treat a successful Actions run as a release sign-off.

Baseline [a514577](https://github.com/boikonur/arduino-proffieboard/tree/a514577) includes the fork's V1–V3 memory, pin, boot and upload changes on top of upstream [dc527b9](https://github.com/profezzorn/arduino-proffieboard/tree/dc527b9). This review traced the path from board selection through compilation, startup, host tools and runtime I/O. Use the [strategy](tests/STRATEGY.md), [case book](tests/CASES.md) and [workflow](.github/workflows/proffieboard.yml) for the next change.

## Scope and evidence

| Area at baseline | What was examined | Remaining limits |
| --- | --- | --- |
| 15 variant files, root configuration, 5 driver files | Three board definitions, linker and debug paths, Arduino recipes, USB identity and host packaging | No installation of OS drivers or debugger access |
| 53 core files and 41 library files | Serial state machines, utility APIs, pin and flash paths, EEPROM, I²S, SPI, Servo, Wire, RTC and example coverage | Runtime experiments targeted the defects below. RTC accuracy, electrical timing and complete API coverage remain open. |
| 147 system files | Startup, boot objects, memory boundaries, DOSFS transports, USB classes, selected peripheral drivers and library composition | Vendored CMSIS headers, DSP code and precompiled tools were inventoried. Their implementations were outside the detailed source review. |
| 50 tool files, 11 test files and the workflow | Launcher arguments, status handling, fixture isolation, compiler compatibility, packaged versus rebuilt inputs | Mock processes cannot validate DFU enumeration, programming or recovery. |
| Downstream application | Four builds from the workflow's pinned public configuration | No private configuration, blade, SD content or installed firmware was changed. |

## Fixed in this development cycle

| Cases | Failure mechanism | Change and evidence |
| --- | --- | --- |
| SD-02, SD-04 | A FIFO-ready indication could precede the last block's CRC result. The driver accepted a failed sector. Receive overrun and transmit underrun could leave polling stuck. | Wait for the final block result after draining the FIFO, limit that additional wait and handle sticky FIFO faults. Retry conservatively from the last unconfirmed sector. Persistent faults reached the configured retry limit. Controls transferred all 128 words. |
| SD-03 | A report of three blocks on a two-block write advanced the retry pointer by 1,536 bytes and wrapped the remaining count to 4,294,966,784 bytes. | Validate the difference from prior progress before advancing on SPI and SDIO. A report of one retries the last 512 bytes, two finishes, and three fails without another transmit. |
| IO-01 to IO-03 | CDC flush required READY even after a disconnect. An unopened UART could wait forever. A rejected CDC submission left the endpoint busy. | Recheck state while waiting. Roll back immediate rejections before enabling interrupts. Verify both polling and yielding paths, retry and callback behavior. |
| IO-05 to IO-08 | Partial I²S reads consumed the tail first. SPI ignored bit order and transferred data at zero length. Wire rejected replies inside onRequest. Servo could index an invalid channel. | Read DMA bytes in order, propagate SAI startup failures, use selected SPI settings, handle empty transfers, enable the request callback to write, initialize empty replies and guard Servo ranges and slots. |
| IO-09 to IO-11 | F9 and the WebUSB override failed compilation. The default URL repeated the scheme. C++ max returned the smaller input. String edits used overlapping copies. | Verify key reports, both URL descriptors, maximum in both operand orders, whitespace trimming, removal and shrinking replacements. The pointer used for overriding the default descriptor has a consistent type across URL lengths. |
| PKG-02, PKG-03, IO-11 | A standalone String build could fail with unresolved _sbrk. Arduino omitted exception tables from its size total. | Group core, system and C libraries for repeated symbol resolution. Count both ARM exception sections. All 18 local size reports matched the DFU payload. |
| HOST-01 | A V3 image smaller than 256 KiB reached the fake transfer tool on all hosts even when the target reported an L433 layout, a shifted base or no alternate. | Require one explicit alternate 0, the expected page layout, a matching initial stack, a Thumb reset handler inside the stub and a bounded image size. All three scripts passed 18 selection and boundary probes each on Windows with Git Bash and a fake transfer process. |
| HOST-02 | Linux and macOS debug launchers always passed eight arguments. | Preserve the complete argument list and exit status. Recorder runs covered zero, seven and ten arguments, including spaces and an empty argument. |

### Why these changes

ST distinguishes a CRC-checked block from FIFO level and byte count. This matters when CMD18 prefetch continues beyond the requested sector. See [RM0394, SDMMC status and clear registers](https://www.st.com/resource/en/reference_manual/rm0394-stm32l41xxx42xxx43xxx44xxx45xxx46xxx-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=1491). The card's written-block count is relative to the preceding multi-block operation. See the [SD Association physical layer specification, ACMD22](https://www.sdcard.org/cms/wp-content/themes/sdcard-org/dl.php?f=Part1_Physical_Layer_Simplified_Specification_Ver7.10.pdf).

The link recipe follows [GNU ld archive group semantics](https://sourceware.org/binutils/docs/ld/Options.html). The descriptor uses the [WebUSB URL scheme field](https://wicg.github.io/webusb/#url-descriptor) once.

## Verification record

The local Windows matrix used Arduino CLI 1.2.0, xPack ARM GCC 15.2.1-1.1 and ProffieOS 8.10. The measured ProffieOS builds used [429a996](https://github.com/boikonur/arduino-proffieboard/tree/429a996). Later example, launcher and documentation changes do not enter those builds. Compare against the same sample at a514577.

| Selection | Payload bytes | Delta | Static RAM bytes | Local DFU SHA-256 prefix |
| --- | ---: | ---: | ---: | --- |
| V1 default | 237,272 | 0 | 29,848 | 40b5b03dc5a1 |
| V2 default | 237,360 | +16 | 29,848 | 625a446bb1d9 |
| V3 high-speed SDIO | 238,336 | +16 | 29,624 | a0171204ae84 |
| V3 standard SDIO | 238,336 | +16 | 29,624 | daaf52ff6de3 |

* The local matrix produced 18 valid image pairs and all three required overlap rejections. All 33 simulated uploader cases passed on Windows with Git Bash. Only five of 54 object members changed in each system archive. They were SDMMC, SDSPI, SPI, Servo and USB CDC. Their order was unchanged.
* Separate review experiments exercised linked ARM code with simulated registers or mocked transport. All 410 storage scenarios passed, including 292 reads, 80 retry-count checks and 38 transmit cases. Each of the four consumer images passed 26 CDC flush, six interrupted write, four deinitialization and four Wire reply scenarios. Another 33 isolated ARM probes covered SPI, Servo and I²S across the three boards.
* These are observations from this review. The extra experiments used temporary fixtures and depend on the linked ABI. They are described in the case book and are outside the automated CI totals. For hosted results, inspect the run for the exact revision in [Actions](https://github.com/boikonur/arduino-proffieboard/actions/workflows/proffieboard.yml).

* All 15 library examples compiled for all three defaults in separate directories. The linked SimpleTone loop produced 440 cycles per 8,000 stereo frames with a simulated I²S sink. See PKG-04 for the example review.
* The 54 extra launcher observations for HOST-01 used temporary copies and simulated listings. They include both mismatch directions, missing alternate or geometry, a shifted base, two targets, IAP, length and reset-vector limits. No board was connected for these checks.

## Next work in order

| Priority and owner | Next change or investigation | Acceptance and rollback |
| --- | --- | --- |
| P0 · host tools | Check the native bundled tool's actual listing on every host and MCU family. The launchers reject unknown layouts and older V3 stubs using the L433 stack. Rebuild the full image with this fork. | Run HOST-01 against recorded listings before HW-02. Stop on unknown geometry or unclear identity. Independently identify V1 and V2. A matching layout cannot detect a same-size substitute or a device swap after the scan. |
| P0 · USB | Resolve the outstanding lifecycle of an asynchronous write queued behind a ring-buffer transfer at suspend or reset. A queued pointer may remain pending after resume. Specify whether the callback indicates buffer release or successful transmission. | Model suspend before and after each completion, late interrupts, reconnect and end. Require one terminal outcome per accepted buffer and no reuse before release. Verify on a host that stops reading. Revert CDC and its archive members together on regressions. |
| P0 · storage and bench | Characterize SD timings with real cards and both bus speeds. The new 1,024-poll limit applies only after the final FIFO burst. Earlier waits still depend on controller timeout flags. | Run HW-04 with measured clocks, latency and independent hashes. Model missing flags before changing additional waits. Revert the affected driver and both archives together on a throughput or correctness regression. |
| P1 · peripherals | Exercise Wire peripheral receive at 31, 32 and 33 bytes with STOP and repeated START. A refill at the exact buffer limit resets the driver count before the receive callback. Review unused timer ownership and SAI shutdown if external clocks stop. | Agree on an overflow policy. Require the exact 32-byte message once, ordered data within bounds, and a clean subsequent transfer. Repeat IO-05 to IO-08 and HW-05. |
| P1 · packaging | Compare the two hosted reports. Rebuild a release archive in a clean environment, reconcile the source version and package index, and verify checksum, installed tools and board discovery. Check the 32-bit Linux helper and Intel macOS binaries on supported hosts. | Run PKG-01 through PKG-03 on the distribution itself. A source build cannot certify the release archive. Keep the previous package available until the candidate passes. |

Use focused topic branches off the current development tip. Review upstream changes against the supported board list before integrating them. Keep source and affected library members in the same commit, record evidence, then fast-forward the development branch. Keep release tags, the default branch and the board index separate from that process.
