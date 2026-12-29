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

## Initial verification record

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

## USB and Wire follow-up

The [Wire change](https://github.com/boikonur/arduino-proffieboard/commit/63f77ea) and [USB change](https://github.com/boikonur/arduino-proffieboard/commit/45e276b) included both packaged MCU archives. Seven of the 54 members in each archive changed. These observations refer to the earlier packaging.

| Case | Reproduced at 1291763 | Corrected behavior and evidence |
| --- | --- | --- |
| IO-12 | Suspend signaled completion while the controller still needed data. A queued write could remain stuck, and unread input or small unsent writes could survive a reset. | The ring stages asynchronous chunks. Suspend retains ownership, reset clears old input and output, and a failed queued transfer releases its buffer once. Across both interfaces and all three boards the lifecycle suite improved from 168 to 612 passes in 612 scenarios. |
| IO-13 | Duplicate suspend overwrote the prior state. Late wake could restore a stale configuration. The no-frame timer disconnected a configured sleeping host. Data completions at wake could disappear. A host closing DTR could strand flush. | Restore only from suspend, distinguish VBUS loss from sleeping, keep the first packet and stop waiting after DTR loss. The four consumer images passed 23 state observations each. Another 42 host-control checks passed across CDC and WebUSB. |
| IO-14 | Odd lengths touched a byte beyond the application buffer. | Copy the final byte individually while retaining halfword packet-memory access. All 780 checks passed, up from 396. |
| IO-15 | At 32 bytes the refill cleared the count. Byte 33 overwrote the start. | Keep the first 32 bytes, report overflow during onReceive and drain the rest. All 510 scenarios passed through polling and again via interrupt entry. This includes 306 Wire cases and 204 lower-level refill controls. |

These observations used linked ARM images with simulated registers, endpoint responses or timer boundaries. The [manual procedures](tests/CASES.md) document the additional experiments outside CI. Timing on a powered board, bus suspend from a real host, cable removal and physical peripheral traffic still need HW-02 and HW-05.

### CDC packet ending

With the V3 connected to Windows, a 64-byte reply could remain pending until the next message. Two of three targeted 64-byte reads missed a 350 ms deadline while the adjacent 63- and 65-byte replies returned. The following reply released all 64 bytes intact. This is separate from the odd-length memory access fixed earlier.

At the end of a CDC burst, terminate a full-size packet with a zero-length packet. Hold the final chunk until acknowledgement or teardown. Keep WebUSB framing unchanged. The expanded IO-14 procedure covers this case. On the linked V1, V2 and V3 images, 228 packet-ending checks passed, including queued writes, reset, close and suspend. The [tested fix](https://github.com/boikonur/arduino-proffieboard/commit/67961f6) changes the C++ wrapper, so it uses the existing MCU archives. The [Windows packaged and Linux rebuilt reports](https://github.com/boikonur/arduino-proffieboard/actions/runs/52502581890) matched all 28 local build outcomes, including the three expected EEPROM overlap rejections.

### V3 hardware follow-up

A temporary CDC sketch built with the 16-second watchdog ran on one V3 under Windows. A flash readback verified its 33,080-byte payload. The earlier test sketch had masked all interrupts around a suspend callback, preventing the timer service from running normally. It required a manual reset. The corrected test holds only the USB interrupt while invoking the handlers. Use a recovery path independent of the handler under test.

| Check | Measured result |
| --- | --- |
| CDC packet ending | All 195 length-prefixed replies passed across payloads of 0 through 64 bytes. All 768 additional replies of 63, 64 and 65 bytes arrived independently. The 256 exact 64-byte reads took at most 16 ms each against a 350 ms deadline. |
| Suspend handling | The board sent 36 reference transfers and 36 with duplicate suspend and resume callbacks. A further 6.8-second pause preserved the borrowed bytes. Each test used a 391-byte buffer behind 0, 1, 63, 64, 128 or 256 ordinary bytes. |
| Reconnect and cancellation | 32 DTR close and reopen cycles passed. Five device-initiated detachments with a pending write removed the Windows port and re-enumerated in 1.13 to 1.17 seconds. No trailing markers crossed sessions. Across the run, all 116 accepted writes released exactly once, including cancellations. |
| Wire | The V3 executed 102 Wire and 68 lower-level streaming scenarios against register inputs held in RAM. All passed. |
| Restoration | The entire 512 KiB flash matched both original reads, including EEPROM. Firmware version, application settings and off state matched after startup. |

HW-02 and HW-05 remain partial. The host did not suspend during a 12-second closed-port observation. Handler calls cannot establish electrical suspend and resume timing. Device detach leaves VBUS present. Repeat with actual host suspend, physical cable removal, WebUSB, a second I2C controller and a bus trace. No change was made to host power policy.

The suspend ordering follows [ST RM0394, USB suspend and resume](https://www.st.com/resource/en/reference_manual/rm0394-stm32l41xxx42xxx43xxx44xxx45xxx46xxx-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=1555). ST also describes the [resume state guard](https://github.com/STMicroelectronics/stm32-mw-usb-device/blob/master/Release_Notes.html).

## Moving firmware inputs to source

The five precompiled inputs below were present at [b0340f0](https://github.com/boikonur/arduino-proffieboard/tree/b0340f0/system).
The compiler identification comes from the objects' `.comment` sections. The LTO counts
refer to objects with `.gnu.lto_` sections.

| Former input under `system/` | Bytes | GCC | Objects containing LTO |
| --- | ---: | --- | ---: |
| `STM32L4xx/Lib/libstm32l433.a` | 2,084,202 | 15.2.1 | 52 of 54 |
| `STM32L4xx/Lib/libstm32l452.a` | 2,088,746 | 15.2.1 | 52 of 54 |
| `STM32L4xx/Lib/boot_stm32l433.o` | 17,572 | 15.2.1 | 1 of 1 |
| `STM32L4xx/Lib/boot_stm32l452.o` | 17,636 | 15.2.1 | 1 of 1 |
| `CMSIS/Lib/libarm_cortexM4lf_math.a` | 3,144,804 | 4.9.3 | 0 of 272 |

With GCC 14.2.1 the old V3 Smoke link failed on `libstm32l452.a` because its LTO stream
was version 15.1 and the compiler expected 14.0. Arduino now [compiles the firmware sources](TECHNICAL.md#editing-a-driver)
with the active compiler. The [CMSIS-DSP import](system/CMSIS/README.md) preserves all 385
exported names from the previous math archive.

In the Windows PKG-03 incremental check, changing only a disposable copy of
`stm32l4_iwdg.c` changed the observed automatic watchdog setup from 8000 to 4000 ms in
emulation. Restoring the file restored the original 8000 ms trace and identical DFU hash.

On Windows, Arduino CLI 1.2.0 with each of xPack GCC 14.2.1 and 15.2.1 produced 25
valid images and three required EEPROM overlap rejections. All enabled watchdog maps
selected the C driver. V3 ProffieOS 8.10 with the sample configuration and an 8-second
watchdog used 144 extra flash bytes and unchanged static RAM with both compilers.
The GCC 15 Smoke boot stubs matched the earlier V1, V2 and V3 images byte for byte.
The [V3 hardware results](tests/WATCHDOG_V3.md) predate the change to source builds.

## SD card reliability and performance

[SD-05 through SD-09](tests/CASES.md#storage-fault-experiments) separate controller timing, card protocol, file integrity and throughput. Keep injected faults on simulated devices.

* SDMMC now waits for the identification clocks after routing the pins, bounds command and FIFO waits and limits busy polling if the tick stops. The [ST initialization sequence](https://github.com/STMicroelectronics/stm32l4xx-hal-driver/blob/master/Src/stm32l4xx_hal_sd.c#L520-L531) specifies the initial clocks. The [RM0394 data timer](https://www.st.com/resource/en/reference_manual/rm0394-stm32l41xxx42xxx43xxx44xxx45xxx46xxx-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=1486) only runs in selected states. The command polling limit uses the [command and response lengths](https://www.st.com/resource/en/reference_manual/rm0394-stm32l41xxx42xxx43xxx44xxx45xxx46xxx-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=1448).
* Preserve multi-block write errors across CMD12 and CMD13 because some status bits clear on read. See [SD Physical Layer 7.10, section 4.10.1](https://www.sdcard.org/cms/wp-content/themes/sdcard-org/dl.php?f=Part1_Physical_Layer_Simplified_Specification_Ver7.10.pdf#page=129). SPI initialization checks the idle, voltage and CRC negotiation results. Both transports reject wrapped erase ranges and compute timeouts using 64-bit arithmetic.
* DOSFS reports exhausted metadata retries. A short write no longer extends EOF to the requested length. Spare clusters may remain allocated. A failed second FAT write still requires checking the card. File access respects read-only handles, fragmented chains and cache ownership. Short backward seeks reuse the current cluster.
* Free-space scans stream the FAT through the existing cache. FAT16 and FAT32 count entries once per sector. FAT12 retains its packed-entry decoder. [Large volume reporting](TECHNICAL.md#sd-cards-and-file-io) follows the [Arduino ESP8266 info64 convention](https://github.com/esp8266/Arduino/blob/master/cores/esp8266/FS.h#L163-L171).

### Evidence

RAM-backed FAT12, FAT16 and FAT32 checks covered 336 deterministic cases and 15,000 mixed operations. Before the fix a failed mirror write could still report a successful 1,024-byte write. The same fault now reports zero accepted bytes and an error through close. In the fragmented-file test, 100 backward seek/read pairs in the same warm cluster went from 200, 200 and 300 extra device reads respectively to zero. Linked ARM checks with simulated hardware covered nine missing-flag paths, four busy-state stalls, 90 FIFO controls, 152 write-stop/status cases and startup on both transports.

On one V3 running at 80 MHz with a FAT32 card and 8 KiB clusters, the 32 KiB raw read rate stayed within 0.1% of the baseline. The 512-byte prefetched raw read rate fell about 2% at 24 MHz and 3.5% at 48 MHz. Compare application latency before changing any defaults. The free-space scan previously took approximately 6.5 and 6.2 seconds respectively, estimated from device timestamps after removing two separately timed FAT reads.

| V3 measurement | 24 MHz | 48 MHz |
| --- | ---: | ---: |
| Full free-space scan | 0.927 s | 0.683 s |
| 32 KiB raw reads | 10.14 MiB/s | 18.65 MiB/s |
| 16 KiB file reads, ordinary | 7.88 MiB/s | 11.82 MiB/s |
| 16 KiB file reads, sequential | 10.93 MiB/s | 21.13 MiB/s |
| 16 KiB file writes | 5.17 MiB/s | 6.50 MiB/s |
| Longest individual write | 126.9 ms | 104.0 ms |

Rates use time in I/O calls including final sync, excluding pattern generation and verification. Each mode passed a 16 MiB scratch write, remount, ten complete comparisons, boundary peeks and another full comparison before deletion. Both FAT checksums, root inventory and free count returned to their initial values. The configured clock and four-bit bus were read from the driver and peripheral. Electrical timing, a second card, real SPI hardware, full application audio and mass-storage handoff remain open under HW-04.

### Write stalls and audio playback

The [SD-10 through SD-13 cases](tests/CASES.md#storage-fault-experiments) distinguish card programming, filesystem work and playback deadlines.

* SDMMC checks transfer state and readiness in the same status response, retaining any earlier error. This follows the [SD Association card status definition](https://www.sdcard.org/cms/wp-content/themes/sdcard-org/dl.php?f=Part1_Physical_Layer_Simplified_Specification_Ver7.10.pdf#page=129) and the [Linux readiness check](https://github.com/torvalds/linux/blob/master/include/linux/mmc/mmc.h#L157-L165). Both transports stop a pending write before changing its owner. The driver cannot safely guess a pre-erase length for an open-ended write. See [section 4.3.4 of the physical layer specification](https://www.sdcard.org/cms/wp-content/themes/sdcard-org/dl.php?f=Part1_Physical_Layer_Simplified_Specification_Ver7.10.pdf#page=47).
* The first allocation after a mount can scan a long occupied prefix. With the first free cluster at 30,380 in a RAM-backed FAT32 image, the search went from 238 individual reads to one ordinary read and 237 sequential reads. It also finds the last free cluster before wrapping back to the hint. A reservation must occupy one uninterrupted run. A saved sequential position can become stale when another file grows, so the allocator checks it again.
* Short SDMMC reads check readiness and faults on every poll, grouping four polls per loop until the existing timer handoff. On a linked V3 image with simulated FIFO status, a continuing 512-byte read with seven empty polls per burst took 962 instructions instead of 1,168. This measures CPU work. Bus latency and card behavior still determine physical throughput.

The instrumented V3 baseline at [f90195b](https://github.com/boikonur/arduino-proffieboard/commit/f90195b) used an 80 MHz CPU, four-bit SDMMC and the same FAT32 card throughout. Eight 1 MiB passes of 512-byte sequential requests averaged 11.48 MiB/s at 24 MHz and 18.35 MiB/s at 48 MHz in I/O calls. The first 16 KiB write when growing the scratch file took 110.8 ms at 24 MHz without playback and 105.0 ms at 48 MHz with playback. Those runs used different loads. They do not isolate the effect of clock speed.

The playback fixture streamed a quiet PCM tone from the card over SAI and DMA. Its 44-sample callbacks followed the [ProffieOS audio output design](https://github.com/profezzorn/ProffieOS/blob/3c991a7ff224b3e486402efcb9f724b517921488/sound/dac.h#L347-L416). The test counted zero-filled samples at the output buffer. It did not record speaker sound or run the full mixer.

| Baseline workload | 24 MHz | 48 MHz |
| --- | ---: | ---: |
| Playback alone, missing samples / total | 0 / 141,064 | 0 / 141,064 |
| 16 MiB overwrite, 512-sample ring | 17,220 / 168,652 | 14,808 / 132,616 |
| Longest write in that run | 43.44 ms | 41.83 ms |
| Longest wait for the transmitter to drain | 41.88 ms | 40.98 ms |
| Missing samples while refilling from SD | 12,392 | 12,488 |
| 16 MiB overwrite, 16,384-sample ring and larger refills | 0 / 162,052 | 0 / 133,232 |

No SAI underrun or DMA error was reported even when the ring emptied. The card can still be busy when the next audio read starts. The larger ring and refill size together bridged the observed delays, at a cost of 32 KiB for one stream. Seven full write passes matched independent CRCs after remount. Both scratch files were verified and deleted. The FAT checksums, directory inventory and free space matched the initial values.

### V3 follow-up with the updated core

The same V3 and card ran an intermediate build with the previous allocator and a cycle counter around allocation, then the [updated core](https://github.com/boikonur/arduino-proffieboard/commit/459e632) with the same counters. Each growth pass created a fresh 16 MiB file after remount. At 24 MHz writes ran alone. At 48 MHz the small ring played audio concurrently. Compare within each row.

| Timed operation | Previous allocator | Updated allocator |
| --- | ---: | ---: |
| 24 MHz maximum allocation time | 106.236 ms | 14.866 ms |
| 48 MHz maximum allocation time | 101.225 ms | 11.193 ms |
| 48 MHz first 16 KiB write | 105.046 ms | 14.616 ms |
| 48 MHz missing samples during growth | 4,544 / 108,064 | 996 / 101,200 |

Two different delays occurred. At 24 MHz the previous allocator run also spent up to 116.605 ms waiting for the transmitter. Its slowest write came at request 976 of 1,024. Streaming the FAT addresses the allocation delay. It cannot remove card programming delays. Treat these maxima as observations on one card.

| Updated core | 24 MHz | 48 MHz |
| --- | ---: | ---: |
| Playback only, missing samples / total | 0 / 141,108 | 0 / 141,108 |
| Overwrite, 512-sample ring | 24 / 132,352 | 32 / 94,776 |
| Overwrite, 16,384-sample ring and larger refills | 0 / 132,176 | 0 / 94,512 |
| 512 B ordinary reads | 1.204 MiB/s | 1.283 MiB/s |
| 512 B sequential reads | 11.412 MiB/s | 18.240 MiB/s |
| 32 KiB ordinary reads | 10.082 MiB/s | 18.446 MiB/s |

The small ring still failed gap-free playback. The updated overwrite runs also saw much shorter card waits. The change in missed samples cannot be attributed solely to the driver. Larger refills and buffering passed both overwrite tests. The 512-byte sequential rate was about 0.6% below the initial instrumented baseline at both speeds, with unchanged median call times of 41 and 25 µs. Fewer simulated instructions did not establish a hardware speedup. Ordinary 512-byte and 32 KiB rates changed by less than 0.1%.

Across the three builds, 16 write passes totaling 256 MiB matched the host patterns after remount. Each session ended with both scratch files absent, both FATs matching the initial checksums and the original directory inventory and free count. Read-only extents included directory sectors, so compare raw hashes within a session. The board's original firmware and settings were restored and verified against a complete flash readback.

## Full ProffieOS mixer

[SD-14 through SD-16](tests/CASES.md#storage-fault-experiments) compare the [8530f4b baseline](https://github.com/boikonur/arduino-proffieboard/tree/8530f4b) with the [updated drivers](https://github.com/boikonur/arduino-proffieboard/commit/4f17137). The physical test used the same 80 MHz V3, four-bit bus, FAT32 card and 8 KiB clusters. An instrumented public ProffieOS 8.10 build used [SetupStandardAudio](https://github.com/profezzorn/ProffieOS/blob/3c991a7ff224b3e486402efcb9f724b517921488/sound/sound.h#L143-L177), the production WAV decoder, all seven player slots, mixer, PendSV and SAI DMA. One or two WAV files played through the amplifier. A bench command loop replaced prop startup and blade controls. Each active player kept its stock 512-sample buffer. There was no microphone recording.

### Small reads

The sequential path now keeps the card clock running without rewriting its control register on every continuation. It skips command setup during an existing CMD18 stream while retaining shared CRC, timeout and retry handling. The ordinary path still issues a separate request per sector.

| Same 1 MiB extent, aggregate MiB/s | 24 MHz before | 24 MHz after | 48 MHz before | 48 MHz after |
| --- | ---: | ---: | ---: | ---: |
| 512 B sequential, 12 passes | 11.416 | 11.995 | 18.300 | 19.771 |
| 512 B ordinary, 3 passes | 1.627 | 1.613 | 1.773 | 1.758 |
| 32 KiB ordinary, 2 passes | 9.797 | 9.841 | 17.494 | 17.637 |

The 68 reads of the complete extent all returned CRC-32 2,805,525,020. The extent was inside the first FAT, away from directory updates. Rates exclude hashing and include final sync. Median sequential call time fell from 41 to 39 µs and 25 to 23 µs. Ordinary 512-byte calls took about 2 µs longer at both speeds. The earlier raw tests used a different extent.

[OpenFast on STM32L4](https://github.com/profezzorn/ProffieOS/blob/3c991a7ff224b3e486402efcb9f724b517921488/common/lsfs.h#L365-L378) uses ordinary reads. Audio and writer requests can evict each other's FAT sectors. The filesystem now remembers consecutive links it has already checked in the cached FAT16 or FAT32 sector for a read-only file. It clears the count on seek and open. The count fits in existing padding. In the four-voice RAM-disk case the player calls triggered 4 FAT reads instead of 256 and one write per FAT copy instead of 64. These are simulated metadata counts.

### Playback deadlines

At 44.1 kHz a full player buffer lasts 11.61 ms. A refill that arrives during an [SD lock](https://github.com/profezzorn/ProffieOS/blob/3c991a7ff224b3e486402efcb9f724b517921488/sound/audio_stream_work.h#L71-L115) can be skipped. An immediate request after unlocking cannot recover a missed deadline. The [mixer](https://github.com/profezzorn/ProffieOS/blob/3c991a7ff224b3e486402efcb9f724b517921488/sound/dynamic_mixer.h#L57-L95) can produce a full DMA buffer while an input is short. Count missing samples separately for each active voice. A short voice need not produce silence in the mixed output.

The table shows missing input samples in each 16 MiB pass. Two numbers separated by a slash are the two voices. Playback without writing passed all eight controls. Each control ran for 3.2 seconds with one or two active voices.

| Workload | 24 MHz before | 24 MHz after | 48 MHz before | 48 MHz after |
| --- | ---: | ---: | ---: | ---: |
| Grow, 16 KiB, one voice | 2,172 | 412 | 236 | 280 |
| Overwrite, 16 KiB, one voice | 7,160 | 0 | 0 | 0 |
| Overwrite, 16 KiB, one voice, request refill | 752 | 60 | 2,832 | 0 |
| Overwrite, 16 KiB, two voices | 0 / 0 | 0 / 0 | 1,220 / 1,220 | 1,924 / 1,848 |
| Overwrite, 16 KiB, two voices, request refill | 0 / 0 | 0 / 0 | 4,460 / 4,444 | 0 / 0 |
| Overwrite, 4 KiB, two voices, request refill | 0 / 0 | 0 / 0 | 0 / 0 | 2,480 / 2,480 |
| Grow, 4 KiB, two voices, request refill | 412 / 412 | 1,100 / 988 | 192 / 192 | 192 / 184 |

The updated 4 KiB overwrite had two more passes at each speed. At 24 MHz all three passed. At 48 MHz the longest writes took 65.551, 6.311 and 10.252 ms. The second pass had no gaps and the third missed 16 samples on one voice during a read. Timing varies even on the same card. The longest baseline write reached 121.145 ms. A refill request after unlock and smaller writes cannot guarantee uninterrupted playback.

Every growth pass missed samples. Prepare files in advance and defer optional writes during playback. When overlap is necessary, [measure the refill budget on the target card](TECHNICAL.md#sd-cards-and-file-io). No buffer sizes, clock defaults or ProffieOS configuration changed.

All 32 write passes, including four extra repeats on the updated core, matched the 512 MiB of expected data after remount. Both WAV files and the write file were verified before removal. Root inventory, FAT checksums and free space returned to their starting values. There were no SAI, DMA, enqueue or short file-read errors. The complete original flash image and application settings were restored and verified.

## SD writes during playback

Use [SD-18 through SD-22](tests/CASES.md#storage-fault-experiments) and the [application guide](TECHNICAL.md#choosing-when-to-save). The application decides which settings can wait and when the card is idle. No driver change can infer that an arbitrary write is disposable. The fork leaves existing ProffieOS configuration, clock selection and WAV playback policy unchanged.

### What protected the mixer

The [same mixer setup](#full-proffieos-mixer) ran on one V3 and FAT32 card at 24 and 48 MHz. Two voices played during the write tests. Each concurrent pass wrote 16 MiB in 4 KiB requests, with an explicit refill request after each unlock. A separate deferred pass queued 4,096 replaceable snapshots over 4.095 seconds. The helper retained just the last generation and length. Only after playback stopped did the callback generate and write the corresponding 16 MiB pattern. These passes measure the effect of removing storage contention. Do not use this policy for ordered data.

The table counts **passes with missing input samples / passes attempted**. It includes development runs and a final repeat. The stock player holds about 11.6 ms per voice at 44.1 kHz.

| Workload | 512 samples, 24 MHz | 512 samples, 48 MHz | 8,192 samples, 24 MHz | 8,192 samples, 48 MHz |
| --- | ---: | ---: | ---: | ---: |
| One or two voices, no writes | 0 / 8 | 0 / 8 | 0 / 2 | 0 / 2 |
| Deferred creation and overwrite | 0 / 8 | 0 / 8 | 0 / 2 | 0 / 2 |
| Grow a new file | 3 / 3 | 3 / 3 | 0 / 1 | 0 / 1 |
| Overwrite an existing file | 1 / 6 | 4 / 6 | 0 / 2 | 0 / 2 |
| Reserve and keep open | 0 / 4 | 3 / 4 | 0 / 1 | 0 / 1 |
| Reserve, close and reopen | 2 / 3 | 1 / 3 | 0 / 1 | 0 / 1 |

Preparing a reservation took 41.6–44.9 ms before playback. The first 4 KiB write then took 0.349–0.634 ms, down from 14.758–19.497 ms when growing a new file. Later writes could still stall. In the last 48 MHz stock-buffer pass, a reserved file had a 64.764 ms write and the two voices missed 4,844 and 4,732 samples. Clean SAI and DMA counters alone did not detect the shortfall.

The 8,192-sample experiment covered about 186 ms when full and cost 107,520 extra bytes of static RAM across seven players. Its longest concurrent write took 28.816 ms, well below the 70.668 ms seen in another run. Its ten passes had no gaps. This is a separate workload sample. It cannot establish a minimum safe buffer size or a worst case for another card.

All 62 write passes matched the expected 992 MiB after remount. All 20 deferred passes had one successful commit apiece with no writes during playback. Both FAT checksums, root inventory and free space matched after removing verified scratch files. The original application, settings and full flash contents were restored and checked.

### Ordinary sector latency

Alternating the old and current driver in one boot removed the small difference seen between earlier sessions. Seven 1 MiB passes per driver and speed gave 1.5857 vs 1.5856 MiB/s at 24 MHz and 1.7254 vs 1.7258 at 48 MHz. Median 512-byte calls took 305 and 280 µs respectively on both versions. Cycle counters attributed roughly 252–254 µs to waiting between command completion and observing a half-full receive FIFO. A shorter setup sequence saved about 1.5 µs before the command but did not improve total time. The fork keeps the original transport sequence.

For a separate file test, each pass read the first 2 MiB WAV file in 4,096 calls. Times include close and exclude checksum work. The buffered reader uses ordinary file access and completes each refill before returning. It leaves no open sequential transfer between requests.

| SD clock | 512-byte API | I/O MiB/s | Wall MiB/s | Median call | Median pass p99 |
| ---: | --- | ---: | ---: | ---: | ---: |
| 24 MHz | Plain `r` | 2.093 | 1.947 | 231 µs | 249 µs |
| 24 MHz | Buffered `r`, 4 KiB | 6.214 | 5.161 | 5 µs | 629 µs |
| 24 MHz | Sequential `rS` | 10.333 | 7.561 | 46 µs | 52 µs |
| 48 MHz | Plain `r` | 2.087 | 1.943 | 232.5 µs | 264 µs |
| 48 MHz | Buffered `r`, 4 KiB | 8.243 | 6.485 | 5 µs | 470.5 µs |
| 48 MHz | Sequential `rS` | 15.568 | 10.017 | 30 µs | 35.5 µs |

Each row uses six passes on the final code, three with each player buffer setting. Reported latencies are medians of the per-pass statistics. The cache speeds up repeated forward reads. A refill takes longer than one sector, so the 99th percentile increases. Repeated isolated reads still pay the device latency. The WAV player continued using its normal unbuffered file path in the mixer tests.

### Filesystem and transport checks

The new reservation path creates an unused name and reserves whole clusters without sending a card erase command. The alternative exclusive open grows normally on fragmented media. Both reject existing files. The application must check every operation and distinguish known space constraints from uncertain failures. A loss of power during FAT or directory updates can still leave an inconsistent volume.

RAM media tests covered FAT12/16/32, fragmented and full volumes, reported allocation units from zero to 8,192 sectors, one or two FATs, cross-cluster long names, short aliases, aligned and unaligned seeks and the last sector of a 4 GiB minus one byte file. Invalid layouts that place a cluster outside the FAT, partition or device are rejected. A simulated metadata lookup could previously hide a failed write by successfully retrying its own read. Both drivers now preserve the first error on the writer and still report transport failures for recovery. In the reproducer, only the first 512 confirmed bytes remained visible after remount.

These tests cover supported DOSFS FAT layouts. They do not establish compatibility with exFAT, every controller, every media condition or all card latencies. Repeat the bench work on other cards and SPI boards. Measure headroom with the actual application and available RAM.

## Stock mixer with WAV read-ahead

Use [SD-23 and SD-24](tests/CASES.md#storage-fault-experiments) with [this ProffieOS branch revision](https://github.com/boikonur/ProffieOS/tree/97818dc04ff4ba7ac6208ca75e80e5f4eb9cfe06). The [reader](cores/stm32l4/DOSFSBufferedReader.h) publishes completed ranges for a single interrupt consumer. ProffieOS can use that data during foreground storage locks. Its automatic global settings path keeps the latest changes until idle. Explicit writes and ordered edits can still block. The board core alone does not change application policy.

The V3 test used the production seven-player mixer, 512-sample rings, two active mono 44.1 kHz 16-bit streams, PendSV and SAI DMA. A bench command loop replaced normal prop startup. Two 16 KiB input slots supplied cached bytes. The two passes used the same FAT32 card and 4-bit bus. Each row covers five 16 MiB files or overwrites in 4 KiB requests, including new growth and both open and reopened reservations. Durations include foreground cache preparation.

| Build and clock | Largest request without added delay | Reopened reservation, largest request | Missing samples, both voices |
| --- | ---: | ---: | ---: |
| Development, 24 MHz | 31.920 ms | 11.521 ms | 0 |
| Development, 48 MHz | 39.819 ms | 10.398 ms | 0 |
| Final, 24 MHz | 31.070 ms | 123.528 ms with delay | 0 |
| Final, 48 MHz | 25.412 ms | 124.132 ms with delay | 0 |

The development harness requested an extra refill after unlock. The final harness relied on the application scheduler alone and added two **120 ms** waits under the foreground lock during each reopened reservation pass. Interrupts remained enabled. These four delays are synthetic. All 320 MiB matched after remount. During the ten final write runs, the decoder checked 7,390,208 input bytes against the WAV patterns, including 4,295,680 served while locked. There were no mismatches, locked decoder file reads, input shortfalls or SAI/DMA errors.

Four separate batches each changed volume 4,096 times during playback. Each produced one new generation after audio and storage became idle. The checked saves took 438–473 ms on fresh scratch paths and restored the expected values after remount. The firmware and EEPROM matched the original full flash image after restoration. Free space, root inventory and both FAT checksums matched after scratch cleanup.

A separate 2 MiB forward read in 512-byte pieces on the final build measured 1.87 and 2.03 MiB/s in ordinary read calls at 24 and 48 MHz. A 4 KiB buffered reader reached 5.92 and 8.08 MiB/s. Median calls fell to 5 µs while p99 rose to 654 and 477 µs. Individual cold reads still depend on the card.

This is digital evidence from one board and one card. RAM-backed FAT12/16/32 tests covered fragmented reads, seeks and interrupted refills. Simulated stalls beyond the cache duration still caused shortfalls. Test additional voices, stereo, effect changes and other cards separately. There is no universal upper bound on usable storage service time in this design.

## Shared WAV storage with up to seven voices

Pair this core with [ProffieOS 8.10 at bcde175](https://github.com/boikonur/ProffieOS/tree/bcde175a0369bcf9f3f7dcce697758de347b24e0/SD_AUDIO.md). Run [SD-25 and SD-26](tests/CASES.md#storage-fault-experiments). The earlier two-slot results above are the baseline. The new V3 default divides 24 KiB among open WAV readers. An otherwise matching V3 build went from 62,560 to 54,600 bytes of static RAM, saving **7,960 bytes** after reader state. Smaller budgets trade away time under a storage lock. V1 and V2 retain ordinary reads by default.

One V3 and one FAT32 card ran the production mixer with 512-sample rings and up to seven independent mono 44.1 kHz, 16-bit streams. A command loop replaced normal prop startup. Each pass grew, overwrote or filled a reserved 16 MiB file in 4 KiB requests and checked it after remount. With two fixed slots, five of six valid writes without synthetic delays had shortfalls. With the shared pool, all ten initial passes at 24 MHz completed without missing samples, including three with added waits. At 48 MHz, eight of ten did so.

* One seven-voice overwrite at 48 MHz included a **138.550 ms** request. All seven voices ran short. One more seven-voice growth pass and five more overwrites at 48 MHz had no shortfalls. Their longest request was 30.946 ms.
* A two-voice pass with two deliberate 120 ms waits reached **140.006 ms** and missed 572 voice samples. The four- and seven-voice passes with 45 and 20 ms waits respectively were clean at both clock rates.
* All checked PCM bytes and remounted files matched. No decoder file reads occurred during foreground locks. DMA and SAI reported no errors. Two batches of 4,096 settings edits during seven-voice playback each resulted in one verified idle save.

Requests include foreground preparation. Seven such streams consume about 84 KiB in 139 ms. Neither a smaller pool nor preallocation can guarantee continuous playback through arbitrary storage stalls. Defer nonessential writes until idle. Repeat with other cards, fragmented files, stereo and actual prop workloads before drawing broader conclusions. These are digital checks without an acoustic measurement.

## Covering long writes with mixed audio

[ProffieOS 67756e7](https://github.com/boikonur/ProffieOS/blob/67756e73af37fb26afdd39f9ac8cc930bbc5a1e8/SD_AUDIO.md) offers a sustained-write mode for stable playback and a separate idle guard for retryable background work. The previous section describes the per-voice path. See [SD-27 and SD-28](tests/CASES.md#storage-fault-experiments). The default GCC 15 V3 build used **54,584 bytes** of static RAM, previously 54,600. The pool remains 24 KiB. No card identity or speed-class tuning is used.

The previous 138.550 ms measurement covered an entire request. It had no command-level trace. New captures separate block transfers, card-ready polling and application delays. One natural 47.463 ms overwrite request included a 46.593 ms wait for the SDMMC transmitter to finish. Card-ready polling peaked at 0.993 ms in that run. Both data and command retry counters stayed at zero. These timings identify a bottleneck on this card without proving what happened inside the original request.

On the same V3 and FAT32 card, two artificial 138.550 ms holds in one seven-voice write caused 58,132 missing voice samples. Waiting for outstanding writes under the lock still lost 61,068 in a separate run. A first mixed prototype preserved the samples but encountered 15 full PendSV queue events. The revised writer skips redundant cache preparation and bounds refill work per dispatch while rendering ahead.

The first reserve build used a stack copy of the output block. All eight initial 16 MiB runs with this build were clean at 24 and 48 MHz. At each speed the board tested growth, overwrite and reopened reservations with two added 138.550 ms holds and two added 155 ms holds in separate runs. Each file verified after remount. There were no missing samples, output checksum differences, locked decoder reads, PendSV queue failures or SAI/DMA errors. These digital tests used a bench loop with seven independent mono WAV streams. They cannot establish gapless playback for unbounded delays, other cards or arbitrary prop workloads.

Nine follow-up writes at 48 MHz brought the total to **17 clean passes and 272 MiB verified**. A natural 77.894 ms overwrite request included a 71.662 ms transmit-active wait and 5.945 ms collecting card status at the same offset. There were no command or data retries. Six added 138.550 ms waits and four added 155 ms waits across the two speeds were covered. All 270,402 queued blocks drained with matching output checksums per run. Both batches of 4,096 volume edits committed once at idle. Free space, root inventory and FAT checksums matched after cleanup. The restored full flash, including EEPROM, matched both original reads.

Only opt in for stable playback where delayed effects are acceptable. Refill speed matters as well as storage lock duration. At one simulated callback per read, repeated 139-callback holds passed all tested offsets with seven mono streams. At 174 callbacks, 9 of 32 cases had shortfalls. Keep a deadline on admission and prefer idle writes. The final paired revision retains the original automatic save code on V1 and V2.

The final native mono path uses the inactive DMA half directly, removing the temporary sample array. With GCC 15 and the write API explicitly linked, the V3 test configuration used 54,592 static bytes. The DAC interrupt's own compiled frame fell from 112 bytes before this work to 48. These measurements do not include the full nested stack or the runtime heap. Check the target configuration and verify the deadline on hardware.

## Shorter WAV delay and live master controls

The [paired ProffieOS build](https://github.com/boikonur/ProffieOS/blob/bf1e8c0433df37a6180a043fbd98dcea3497a8c3/SD_AUDIO.md#choosing-a-write-policy)
packs seven WAVs into a signed 19-bit sum. The previous reserve stored
fully processed samples. The new one adds speech, the beeper and master
gain at output. WAV changes can wait for up to 155 earlier blocks
(154.65 ms), down from 185 (184.58 ms). A foreground request still has
to reach the mixer. Keep interactive playback outside this mode.

[SD-29](tests/CASES.md#storage-fault-experiments)
exercises the controls separately from the seven voices. In a host
comparison against direct playback, 336 individual WAV mutes followed
exactly the queued audio. The tests varied gain and live inputs and
checked every possible seven-voice sum. In a separate slow-read series,
all 3,072 simulated holds completed without underflow while active.
One case lost four samples after drain, during normal playback.
Longer holds also reached the reserve limit. Defer nonessential writes.

With the API retained, V3 GCC 15 static RAM fell from 54,592 to 54,576
bytes. GCC 14 went from 54,576 to 54,568. The storage budget is unchanged.
Both compilers used 240 bytes from the DAC handler through dispatch to
the streams, previously 280. The handler now includes the accumulator,
so comparing only its own frame would miss the former nested mixer frame.
This excludes the stream implementations, interrupt context and heap.
The change used 1,088 more bytes of flash with GCC 15 and 1,104 with GCC 14.

On one V3 with a FAT32 card, 15 seven-voice passes at 24 and 48 MHz
verified 240 MiB after remount. The control test deliberately muted one
block every MiB. All 240 changes silenced the next generated block and
restored output on the following one. The longest interval from setting
gain to completing the silent block was 0.849 ms rounded up. This digital
measurement excludes command dispatch, DMA playback and speaker latency.

All voice samples were supplied. All 293,887 queued blocks drained with
matching per-pass checksums over the signed sums. The longest natural
write request was 134.731 ms, including 121.962 ms with transmission
active. Eight added 138.55 ms waits and eight added 155 ms waits ran
across the two speeds. The largest elapsed request was 162.117 ms.
Including preparation, holds, flush, close and drain, this series averaged
0.82 MiB/s. A writer waited up to 928 ms outside the transaction before
admission. Keep a deadline and continue serving the main loop on refusal.

## SD-30 · Admission during seven-stream writes

The [paired ProffieOS build](https://github.com/boikonur/ProffieOS/blob/6aa60f5ebc3d0e92d094bd56ebd047828ce37e67/SD_AUDIO.md#choosing-a-write-policy)
reduces maximum added WAV lead from 154.65 to 150.66 ms for cached
44.1 kHz 16-bit mono input during an opt-in transfer. The ordinary mixer
uses no such queue. A foreground writer can append one adjacent 4 KiB
chunk if the second coverage check succeeds. On each pass the decoder
uses resident data before starting card reads. Full small-window
prefetch reduces switching between WAV files.

The policy uses the playable samples already in memory. It needs no
card identifiers or speed-class table. With an earlier core or other
file formats the longer queue stays in place. Use a deadline and defer
if admission cannot be obtained. Always check completion, including
after a short write. One early 150-block experiment returned drive error
17 on the final chunk even though the entire file verified after remount.
The trace did not isolate the cause. Simulated delayed failures produced
both correct and damaged files of the expected length.

The V3 bench used seven independent files, the real decoder and mixer,
and digital measurements with a dedicated loop. At 24 and 48 MHz, the
baseline transferred 128 MiB at 0.716 MiB/s. An initial 151-block run
with ordinary file modes reached 0.814 MiB/s using one chunk and
0.946 MiB/s allowing pairs. A second design packed the same audio into
104 bytes per block and used a stricter threshold. Its single-chunk
rate fell to 0.651 MiB/s. The selected path retains 105 bytes per block.
A repeat on the selected build verified all eight single-chunk files
at 0.818 MiB/s. A natural 130.549 ms request included a 122.719 ms
transmit-active wait. All seven voices remained continuous. These
wall rates include startup, injected waits, completion, close
and drain. Creation or reservation and readback are separate.

Run [SD-30](tests/CASES.md#storage-fault-experiments) before lowering
the queue or changing refill order. All 192 standard simulated
seven-mono cases passed. In an extended slow-reader sweep, all 258
cases passed at 160 callbacks and 254 passed at 165. Two alignments
lost 27 or 12 samples on one input each, with pairing both enabled
and disabled. A separate 169-callback stress test passed 37 of 96
cases versus 75 previously. Do not extrapolate the bench to all cards.
Use idle writes when continuous output matters more than write latency.

The default V3 images retained 54,560 B (GCC 14) and 54,576 B (GCC 15)
of linked static RAM, adding 208 B of flash each. The DAC path up to
stream dispatch stayed at 240 B. The optional two-chunk example uses
32 B of foreground stack instead of 24 B. The separate coverage check
uses 40 B. Frame sizes do not establish peak nested stack use.

## SD-31 · Completing the last physical sector

A reopened 16 MiB reservation reached the end of the V3 test card.
The last 4 KiB write returned 4,096 and the immediate file status was
zero. While collecting deferred status, CMD13 returned 0x80000900
with OUT_OF_RANGE set. The SDMMC cursor was 31,116,288, the physical
sector count. Wait, flush and close returned error 17. All bytes still
matched after remount. A second test reproduced that sequence with a
simulated end-aligned FAT32 file in ordinary and sequential modes.

The driver now checks capacity from the CSD under the card lock. It
ends the open-ended write before the final sector, collects status
and uses CMD24 for the last sector. No error bit is masked. Command
tests include byte-addressed cards, block-addressed cards, partial
retries, pending owners and requests spanning the media boundary.
If locking completes an earlier write with an error for this file, the
driver does not send its next chunk. Another owner can proceed after
file-specific failures. Injected range, write-protect and ECC errors on
the last block still fail the transfer. See [SD-31](tests/CASES.md#storage-fault-experiments).

On the instrumented V3, two independent 48 MHz reopened reservations
each completed the seven-sector prefix and one final sector at LBA
31,116,287. Both verified after remount with all seven voices continuous.
The SPI path is unchanged. Check the physical address before claiming
coverage on a second card. A partition can stop short of the end.

## Next work in order

| Priority and owner | Next change or investigation | Acceptance and rollback |
| --- | --- | --- |
| P0 · host tools | Check the native bundled tool's actual listing on every host and MCU family. The launchers reject unknown layouts and older V3 stubs using the L433 stack. Rebuild the full image with this fork. | Run HOST-01 against recorded listings before HW-02. Stop on unknown geometry or unclear identity. Independently identify V1 and V2. A matching layout cannot detect a same-size substitute or a device swap after the scan. |
| P0 · USB bench | Verify suspend on an enumerated host, then physical removal during queued transfers. Compare throughput, interrupt latency and callbacks on both MCU families. | Run HW-02 and IO-12 through IO-14. Require recovery without a power cycle, no cross-session bytes and one release for every accepted buffer. Check audio timing under sustained writes. |
| P0 · storage and bench | Repeat SD-15, SD-16, SD-18, SD-20, SD-21, SD-23, SD-24, SD-26, SD-28, SD-29, SD-30 and SD-31 across cards and on physical V1/V2 SPI where applicable. Measure refill headroom and save latency under a prop workload, including fragmented media. | Finish HW-04 with a bus capture, audio and safe USB handoff. Preserve the previous build and a checked media image for rollback. |
| P1 · peripherals | Confirm the Wire boundary with a second controller and bus capture. Review unused timer ownership and SAI shutdown if external clocks stop. | Run IO-15 and HW-05. Check overflow status in the callback and ensure a clean next message. |
| P1 · packaging | Compare the two hosted reports. Rebuild a release archive in a clean environment, reconcile the source version and package index, and verify checksum, installed tools and board discovery. Check the 32-bit Linux helper and Intel macOS binaries on supported hosts. | Run PKG-01 through PKG-03 on the distribution itself. A source build cannot certify the release archive. Keep the previous package available until the candidate passes. |

Use focused topic branches off the current development tip. Review upstream changes against the supported board list before integrating them. Commit source and tests, record evidence, then fast-forward the development branch. Keep release tags, the default branch and the board index separate from that process.
