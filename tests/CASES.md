# Proffieboard test cases

Use the [strategy and result form](STRATEGY.md) to record each run. Each row or numbered procedure is a separate case. **CI** identifies existing checks. **Review** requires a person to perform or evaluate the experiment, even when using a simulator. **Bench** requires hardware approval and its own purpose-built firmware. Do not mix the three results.

## Package and build

### PKG-01 · Clean installation and board discovery · P1 · CI and review

1. Start with a new sketchbook and the pinned tools in the [runner guide](README.md). Place the platform under a single vendor and architecture. List the boards in Arduino CLI and check their menu defaults in the IDE.
2. Select V1, V2, then V3 in turn. Build Smoke without saved options. On V3 reselect the saved `sdspi` option, then build with USB and storage disabled at 8 MHz.
3. Expect exactly the [three board IDs in boards.txt](../boards.txt), matching version and MCU macros, resolvable linker and debugger scripts, SPI on V1/V2 and high-speed SDIO on V3. The V3 legacy choice uses standard SDIO. Save the board list, menu selections and build logs. CI checks the definitions and builds. Inspect actual IDE discovery manually.

### PKG-02 · Consumer and size regression · P1 · CI and review

1. Use a disposable checkout of ProffieOS 8.10 at the upstream workflow revision. Repeat on Linux with the pinned audio-sd revision and keep its results separate. Enable only the supplied default Proffieboard configuration. Keep a second untouched copy for comparison.
2. Build the three defaults, V3 with `dosfs=sdmmc` and V3 with `watchdog=8s`. Compare each successful image with its baseline. Subtract 16 from DFU file size and compare with the linker's image end minus 0x08000000. Independently compare Arduino's printed size and the allocated flash sections.
3. Expect five successful consumer builds without unresolved symbols, LTO mismatches or undeclared memory regions. Record payload and static RAM per selection. Investigate any unexplained delta, including missing exception tables. CI checks the payload against the linker. The printed-size comparison is manual.

### PKG-03 · Firmware provenance and incremental builds · P0 · CI and review

1. Run the same matrix on Windows and Linux with the pinned compiler. CI rejects `.a`, `.o`, `.obj` and `.lib` inputs in the firmware directories. Check the [CMSIS-DSP source digest and groups](../system/CMSIS/README.md). In BoardChecks, run the linked 16-point Q15 FFT on a half-scale impulse at sample 4. Expect magnitude 1024 and −90° rotation per bin, allowing one unit of truncation per component.
2. Compare board, sketch, overrides, outcome and payload sizes in both reports. Expect 25 valid images and three deliberate overlap rejections per job. Save maps and full DFU hashes. Investigate size or symbol changes against a same-toolchain baseline. Builds with embedded timestamps can have different hashes. Repeat on the distributed package before release.
3. In a disposable sketchbook, build V3 Watchdog with `usb=none,watchdog=8s` and the runner's C++ flags. Use `check_watchdog` to verify 8000 ms. In that copy only, pass 4000 instead of `timeout` to `stm32l4_iwdg_enable` inside `stm32l4_iwdg_auto_enable`. Rebuild in the same directory without cleaning. Expect 4000 ms in emulation and a different DFU hash. Restore the C file and rebuild. Expect 8000 ms and the original hash. Never upload the modified sketch.
4. When changing GCC, use separate clean build directories for each version. Check the linked driver, boot and DSP cases on both MCUs. Record any LTO version errors with the offending path.

### PKG-04 · Bundled examples and pin use · P1 · Review

1. List the sketches under each library's examples directory. Build all 15 examples with the defaults of V1, V2 and V3. Use a separate build directory per board and example, especially when compiling in parallel. Save the 45 outcomes and inspect every unexpected failure. Do not upload the examples.
2. Check EEPROM Clear against the pin tables. V1 and V2 must skip the indicator. Only V3 should configure the status LED at pin 26. No example should treat pin 13 as a status LED. For EEPROM Get, supply ten nonzero name bytes in a mock record and check the nine-character limit.
3. Check that the ADC pins in EEPROM Write, EEPROM Update and Knob actually support conversion on the selected board. On real fixtures, verify that shared functions are disconnected before using a pad.
4. For SimpleTone, inspect 8,000 simulated stereo frames at 8 kHz. Expect identical left and right values with 440 full square-wave cycles, no growing frame counter and phase back at zero. Verify actual clock and output separately on a bench.

## Image integrity and memory

| ID and priority | Setup and action | Pass criteria and evidence |
| --- | --- | --- |
| IMG-01 · P0 · CI | For each valid ELF, check that the map selects the boot stub and exactly the matching startup assembly from the generated core. Inspect both vector tables. Compare DFU and IAP excluding suffixes. Emulate normal reset and a pending DFU request with RAM unmapped. | L433 boot MSP is 0x2000C000, L452 is 0x20028000. The 1 KiB stub precedes the app at 0x08000400. IAP is exactly the app. Both CRCs and IDs match. Both handoffs use the destination stack and vector base, clear the request and avoid RAM writes. Save map and case log. |
| IMG-02 · P0 · CI | Run Retain, BoardChecks and synthetic linker boundaries. Fill general RAM through the stack limit, then add a byte, with and without dedicated SRAM2. Repeat flash exact fit and plus one with a RAM initializer and EEPROM marker independently present or absent. | No alias overlap or zero addresses. Dedicated use limits general RAM to 48 KiB or 128 KiB. Only ordinary images can borrow the second bank. Exact fit links. Flash overrun and dedicated RAM overflow fail for the intended reason. Each LayoutCheck must report reserved EEPROM overlap. Keep the diagnostic. |
| IMG-03 · P0 · CI | In simulated memory, invoke the compiled flash API on invalid, wrapped, misaligned, protected and last usable page ranges. Inject unlock and controller errors. Fail EEPROM initialization once, retry and inspect both ends. | Invalid operations never program or erase. Failures are reported and the controller relocks. A retry initializes usable storage. First and last bytes read back as written. Retain the failing address, control register trace and return code on any discrepancy. |

## Storage fault experiments

Use a linked consumer ELF and matching DFU. Locate symbols in that exact build. In a Thumb emulator, map the load segments, RAM and SDMMC registers. Stub the lock and unlock at the transport boundary, log command writes and supply matching command responses. Trace the FIFO word count, returned status and retry addresses. Verify a successful control before each fault. Stop after a fixed instruction budget and record exhaustion as a failure. Never inject these faults into a live filesystem.

### SD-01 · Speed switch · P1 · CI

Use the compiled CMD6 selection helper. Supply 64 bytes with nonzero current and selected function 1, then truncate the response, clear current, return function 0, and return a rejected or different function. Only a complete, powered, confirmed function 1 may select high speed. Preserve the response bytes and decision. The bench case checks the actual clock.

### SD-02 · Last burst and error flags · P0 · Review

1. On both V3 speeds, request one 512-byte sector at LBA 10. Run CMD17 and prefetched CMD18 independently. Feed words 1 through 128 in eight-word bursts. Signal block CRC success only after the final burst. Expect 128 ordered words, one attempt and success.
2. Repeat with CRC failure after word 64, then during the last eight words, then a timeout immediately after the final word. Repeat with RX overrun alone and with FIFO-ready asserted. Keep the fault active on every retry.
3. Expect no success for a failed sector. With the default retry setting, five failed attempts end in a read error. A transient fault followed by a clean sector must return only the clean data. Verify stop, flag clearing and restart at the correct sector. On a multi-block request, confirm no unverified trailing block is credited.

### SD-03 · Partial multi-block writes · P0 · Review

Request two blocks at LBA 10 from a marked 1024-byte buffer. Force the multi-block write into recovery. Supply the following big-endian ACMD22 replies using both SPI and SDIO. Stop at the next transmit entry and inspect the pointer and count before dereferencing.

| Card report | Expected next action |
| --- | --- |
| 0 | Retry the same 1024 bytes with a finite retry allowance. |
| 1 | Advance to LBA 11 and byte 512, send 512 bytes. |
| 2 | Finish successfully without another transmit. |
| 3, 0xFFFFFFFF, or a reply shorter than four bytes | Report a write error. Do not issue another transmit. |
| Seven blocks already committed in this stream, reports 6, 7, 8, 9 and 10 | Reject 6 and 10. Treat 7, 8 and 9 like the first three rows respectively. |

### SD-04 · Data underrun · P0 · Review

Run an acknowledged CMD24 with 128 FIFO words and successful block completion. Then inject TX underrun at word 64 alone, with FIFO-ready, and at final completion. Keep command responses healthy. Expect success for the control. Persistent faults must exhaust the configured retries and report a write error. Check that the driver clears the fault and a new healthy write completes. Save the command and FIFO trace.

### SD-05 · Startup, missing flags and busy cards · P0 · Review

1. On V3 trace the initial pin routing, identification clock, delay and CMD0. At 400 kHz allow at least 74 clocks **after** CK and CMD reach the card. On V1/V2 supply a valid CMD8 echo, then the legacy idle plus illegal-command reply. Both should mount. Repeat with no response, a corrupt echo, a failed CMD0 and a failed CMD59 with CRC enabled. Reject each bad initialization before reading CID.
2. On V3 suppress command sent, command complete, FIFO-ready, last-block or transmit-idle separately. Repeat with a running tick, a tick crossing the low-word wrap and a frozen tick. Hold ACMD41 in idle and CMD13 in programming during recovery, sync and erase. Require bounded failure without reading empty FIFO words or writing into a full FIFO. Delay readiness by 31, 32, 33 and 513 polls to check the fast and slow paths. Save the instruction limits, result and words transferred.
3. On each transport pass zero blocks to read, write and erase. Expect success without locking or touching the card or buffer. Model an erase ending exactly at sector 0xFFFFFFFF, then one ending beyond it. Expect the first to preserve the final address and the second to fail before any command. Multiply 131,072 units by 63,000 ms and divide by 1,024. Expect 8,064,000 ms before offsets. Use simulated commands only.

### SD-06 · Write completion · P0 · Review

Return a write error only in CMD12, then a clean CMD13. Repeat with the error only in CMD13 and with both clean. Exercise immediate and deferred sync, including a failure to obtain status. The writer must observe the first error even if the status bit clears on read. A failed stop must not cause another status retry in the same lock. Record stop count, state and caller status.

### SD-07 · Shared caches and failed writes · P0 · Review

Use separate RAM-backed FAT12, FAT16 and FAT32 volumes. Save the directory, both FATs and file contents before each fault.

| Procedure | Expected result |
| --- | --- |
| Alternate cluster allocations between two files containing different byte patterns. Access bytes immediately before, at and after each cluster boundary with getc and putc while the other file occupies the shared cache. | Each byte follows its own chain. The other file and any guard sectors stay unchanged. |
| Try setting EOF or reserving clusters through a read-only handle. Exercise the same operations on a writable control. | Read-only attempts fail without changing length, allocation or contents. The writable control succeeds. |
| Fail a dirty eviction from a second handle. Then return a late error after partially replacing a cached sector. | The original writer sees the error. A later read cannot reuse corrupted bytes under the previous sector number. |
| Inject one through four consecutive drive errors separately on each FAT copy with three retries configured. Repeat with removal and invalid-sector errors. | A transient drive fault recovers. Exhaustion leaves an error and dirty metadata. A mirror failure can leave divergent copies. Never report success or publish a stale read. |
| Append 1,024 bytes to a 512-byte file. Force zero or partial acceptance, close and remount. Repeat for an overwrite, seek beyond EOF and later append. | The error remains visible. Zero accepted bytes leave the original length. Accepted bytes can extend the length only to their actual end. Check contents and remaining chain independently. |

### SD-08 · Capacity and stream behavior · P1 · Review

1. Independently count the free entries in each RAM image. Test a FAT ending on a complete sector and one with unused tail entries, a packed FAT12 boundary, FAT32 reserved high bits and a dirty cached entry. Compare with `f_getfreespace`. Include totals and used counts above 4 GiB. Expect `info64` to match, and `info` to fail without changing its destination on overflow.
2. Fail a scan read, final sync and both together. Require an error, unchanged output and a cleared scan flag. A subsequent ordinary metadata lookup must not request prefetch. Compare the number of sectors fetched to the occupied portion of the FAT.
3. In a fragmented file, warm the current cluster and peek the same byte 100 times. Check the returned byte and unchanged position. Expect no additional device reads within that cluster. Cross back one cluster and verify the preceding byte. Check EOF, closed handles, positions past the end, counts above INT_MAX, and write, flush and close errors through Arduino File.

### SD-09 · Reproducible card measurements · P1 · Bench

Use HW-04 media and record the board, host, CPU speed, bus width, driver mode and card layout. Disable USB mass storage during file access. Save the root inventory, FAT checksums and free space. Reject any pre-existing scratch name. Never use raw writes for this case.

1. Remount at each speed. Measure two free-space scans and compare counts. Time the same read-only extent using 512-byte, 4 KiB and 32 KiB requests. Record ordinary and sequential modes separately. Hash each extent and repeat within the same media session.
2. Generate 16 MiB of little-endian 32-bit words. For zero-based word index `i`, use `(0x53543541u + i * 2654435761u) ^ (i >> 3)` with 32-bit arithmetic. Independently calculate CRC-32 on the host. Write a new file in 16 KiB requests, flush, close and remount. Expect the allocation to increase by 16 MiB on an 8 KiB cluster volume.
3. Alternate five ordinary and five sequential full reads. Compare every word, byte count and CRC (4,108,338,433). Repeat the first MiB in 512-byte requests (CRC 1,072,009,215). Check repeated peeks and seeks at sector, cluster and EOF boundaries. Record maximum request latency including any card stalls, sync time, total time in I/O calls and elapsed wall time.
4. Verify the entire scratch file again before deleting it. Remount and require matching original FAT checksums, directory inventory, free space and absent scratch name. Stop on any discrepancy. Repeat at the other speed. Complete HW-04 separately for electrical timing, other media, USB handoff and playback.

### SD-10 · Waiting for a write to finish · P0 · Review

1. On a simulated SDMMC card, return transfer state without readiness (0x0800), programming with readiness (0x0F00), then ready transfer state (0x0900). Require all three polls. Repeat for single write, stopped multi-block write, deferred sync and erase. Hold each incomplete state with live and frozen ticks. Expect bounded failure. See [SD Physical Layer 7.10, sections 4.3.4 and 4.10](https://www.sdcard.org/cms/wp-content/themes/sdcard-org/dl.php?f=Part1_Physical_Layer_Simplified_Specification_Ver7.10.pdf#page=47).
2. Put write protection only in the final 0x04000900 response after 0x0800. Move it to the first response and finish clean. Require the error in either order. Never combine state or ready bits from different polls.
3. On SPI and SDMMC, queue two adjacent writes with the same status pointer, then repeat with different pointers and with an immediate writer. Only adjacent writes with the same owner may continue the stream. Fail the first stop or status poll. Verify the original file sees its error and the next file never inherits it as its own deferred status.

### SD-11 · Mixed allocation and first write · P0 · Review

Use RAM-backed volumes only. Record both FAT copies, the file chains and all erase ranges.

1. Fill a FAT12, FAT16 or FAT32 image except for one cluster. Move that hole across a FAT sector boundary, immediately before the allocation hint and to the final cluster. Repeat with no hole. The allocator must find the single hole on either side of wrap and only report full when none remains. Include packed entries 341 and 682 on FAT12 and a free entry with nonzero reserved high bits on FAT32.
2. On FAT32, mark clusters 2 through 30,379 in use, start at 2 and allocate one cluster after a cold mount. Expect 30,380. Check that the first lookup uses an ordinary read and adjacent FAT cache misses use sequential reads. Fail an intermediate read and then the stream stop in separate runs. Require an error before publishing a cluster, a cleared scan flag and ordinary metadata reads afterward.
3. With 8 KiB clusters, test allocation units of 32, 128 and 8,192 sectors. Put a guard file in the middle or at the end of a proposed run. Reserve one and two units. Neither the reservation nor its erase range may touch the guard. Reject impossible geometry. With a sequential file open, let an ordinary file occupy the next suggested cluster and extend the first file again. Remount and verify both contents and FAT copies.
4. Reserve just below, at and above cluster and unit boundaries. Write a short prefix, close, reopen with the original limit and check both prefix and byte limit. Reject invalid starting clusters before truncation. Never use live media for these cases.

### SD-12 · Short sequential reads · P1 · Review and Bench

1. Simulate a continuing 512-byte CMD18 request with the half-full flag arriving after 0, 1, 7, 17, 31 and 32 empty polls per burst. Count executed instructions separately from elapsed time. Check aligned and unaligned buffers, partial transfers, missing flags, overrun and CRC errors in the last burst. Require correct byte order, intact guard bytes and the same timer handoff at 32 misses. A late failure must retry the affected data or return an error.
2. Follow SD-09 on a V3. At each bus speed, repeat the same 1 MiB extent eight times with 512-byte prefetch. Compare with ordinary 512-byte requests and a 32 KiB control. Require identical hashes for the same extent within a session. Divide total bytes by total time in I/O calls. Record wall time, median, 99th percentile and maximum separately. Repeat with the same card and firmware instrumentation before claiming a hardware speedup.

### SD-13 · Sustained writes during playback · P0 · Bench

Use HW-04 safeguards and a verified recovery image. Disable USB storage. Keep the output quiet and leave motion and blade actions disabled. Check both scratch names are unused and there is at least 128 MiB free.

1. Create a 2 MiB mono signed 16-bit little-endian PCM file. Repeat a 100-sample sine cycle at peak 150, truncating to file size. Round to the nearest integer. Expect CRC-32 230,063,347. Remount and check every sample. At 44.1 kHz, prime a 512-sample ring and feed SAI by DMA in halves of 44 samples. Run playback alone for 3.2 seconds. Require no missing samples, DMA errors or SAI underruns.
2. Grow a new file to 16 MiB in 16 KiB requests, then overwrite the allocated file. Use a distinct pattern per pass. For zero-based word index `i` and generation `g` starting at 1, use `(0x8c074361u + i * 2654435761u) ^ (i >> 3) ^ (g * 0x3e6fb1d9u)` modulo 2³². Time the first request separately, including allocation, and record later transfer waits, stop, status, flush and close. Remount and compare every word and an independent host CRC after each pass.
3. Repeat with playback active. Refill from the same card between writes in multiples of 256 samples. Compare the 512-sample ring with refills of up to 256 against a 16,384-sample ring with refills of up to 2,048. Count zero-filled samples by operation, longest gap, callback intervals, DMA errors and peripheral underruns separately. Require real samples plus zeros to equal 44 times the callback count. Any zero fill fails gap-free playback even if the peripheral reports no errors.
4. Verify each file again before deleting only files created by the run. Remount and check directory inventory, free space and both FAT checksums. Repeat at each bus speed. Restore the original firmware, compare flash and confirm application settings. Report instrumented output and any acoustic capture separately.

### SD-14 · Verified cluster links · P0 · Review

1. On a RAM disk with 8 KiB clusters, prepare four 2 MiB contiguous audio files on separate FAT32 sectors. Open them read-only. Consume 12, 8, 16, 8 and 468 bytes from each to model WAV header parsing and the first aligned boundary. Open a fifth file for writing. Alternate 1,024 appends of 16 KiB with a 512-byte read from each player. Count FAT reads and per-copy FAT writes *during the player calls*. Compare every byte, remount and inspect both FATs.
2. Repeat on fragmented FAT16 and FAT32 chains, including the final slot of the sector, high reserved bits, early end markers and a volume ending mid-sector. Evict the FAT sector between player calls. Continue without a lookup only for links already checked in that sector. A jump to a different cluster must follow the actual FAT. Check the first unverified link with a read failure. Require the exact returned data or an error.
3. Alternate buffered reads and getc. Seek within and across clusters, close and reuse the handle for another file. Verify that seeks and reopen discard the previous run. A second writer on the same file must be refused while a reader is open. An update handle and FAT12 must use the ordinary chain walk. Compare the file structure size and static RAM with the previous build.

### SD-15 · Streaming clock and small reads · P1 · Review and Bench

1. In the linked V3 driver, observe clock writes and command sequences for CMD18. Start at the configured clock, continue at the next sector and then jump. Alternate sequential and ordinary reads. A continuation must keep the existing clock and avoid a new command. A discontinuity must still stop the stream. Check sync, the automatic stop threshold, port lock pairing, retry offsets, CRC, overrun and timeout. Include failures of CMD12 and CMD13.
2. On HW-04 media with no writer active, choose a fixed 1 MiB extent outside directory data, for example 256 sectors into a FAT with at least 2,304 sectors. Read only. At each V3 speed run 12 prefetched 512-byte passes, three ordinary 512-byte passes and two 32 KiB controls. Repeat with the updated core on the same card and extent, with identical instrumentation. Require all CRCs to agree. Compare rates from summed I/O time including sync and report wall time separately. Do not infer the WAV player rate from CMD18.

### SD-16 · Production mixer during writes · P0 · Bench

1. Apply SD-13 recovery, quiet output and media safeguards with three unused scratch names. Use ProffieOS 8.10 on a V3. Run SetupStandardAudio, the stock WAV readers, the seven player slots, mixer, PendSV refill and SAI DMA. Use a test command loop with motion and blade actions disabled. Leave the buffer at 512 samples per player. Keep ordinary file reads for OpenFast.
2. Generate two separate 2 MiB files, each including a 44-byte PCM WAV header. Use mono 44,100 Hz, 16-bit samples and 441 Hz and 882 Hz sine waves with peak 150, rounded to the nearest integer. Repeat a 100-sample table. With a standard 16-byte fmt chunk, expect CRC-32 527,027,528 and 2,501,662,201. Verify after remount. Warm up for 100 ms. Run one and then two voices for 3.2 seconds without writing. Require active output, no lost samples and no DMA or SAI errors.
3. Write the SD-13 pattern to a fresh 16 MiB file and then overwrite it. Lock SD around each write. Compare 16 KiB writes with the standard unlock against the same requests followed by an explicit refill request after unlock. Repeat with two active voices and add a 4 KiB variant with explicit refills. Repeat growth separately with the smaller requests. Time the first write, longest locked interval, refill reads and final flush and close. Remount and verify the full pattern and host CRC after every pass.
4. Count returned samples on each active input before summing, as well as underflow events, rejected refill requests, callback spacing, queue failures and SAI and DMA faults. For each voice, the delivered and missing counts must sum to 44 times the number of callbacks. Check the stock underflow counter against short non-EOF input calls. Any missing sample fails continuous playback. Do not count two simultaneous channel gaps as twice the elapsed silence.
5. Verify the files again and delete only verified scratch files. Remount, compare the SD-09 inventory and both FAT copies, repeat at the other speed and restore the application. Record the verified flash comparison and settings. Keep timing results separate from the byte and CRC verdicts.

### SD-17 · VFAT directory search · P1 · Review

1. On RAM-backed FAT12, FAT16 and FAT32 volumes with long names enabled, create WAV filenames of 8, 24, 128, 254 and 255 ASCII bytes including the extension. Close the files and remount. Search for each exact name and then replace its first character with `?`. Require the expected name and a complete, terminated pattern.
2. Enumerate `*.wav` using `f_findfirst` and `f_findnext`. With the default path limit, a 256-byte pattern must return `F_ERR_TOOLONGNAME`. Reuse the search object with a valid wildcard and confirm normal iteration.
3. Build with the standard configuration. Check that the pattern capacity equals `F_MAXPATH`, the offset of `find_clsno` remains 536 bytes and the size of `F_FIND` remains 544 bytes. Compare the firmware with a fixed build time.

### SD-18 · Deferred settings · P0 · Review and Bench

1. Run [SaveWhenIdle](../libraries/DeferredSave/examples/SaveWhenIdle/SaveWhenIdle.ino) with a RAM destination. Queue a burst of distinct values. Block service first with playback, then with the storage lock. No commit may start. Fail a commit, retry at idle and check the last value. During a callback, queue a newer value and call service recursively. The nested call must return Busy. The newer value must survive both success and failure of the outer call.
2. Repeat SD-16 with two voices. At 1 ms intervals queue 4,096 snapshots containing a generation and the requested length growing in 4 KiB steps. Gate each service call with live amplifier, stream and lock state. Require zero callbacks into storage, zero short non-EOF mixer inputs and 4,095 superseded snapshots. After stopping, simulate a held lock and a failed callback before permitting a save.
3. At idle, under exclusive ownership, regenerate and write a 16 MiB pattern from the latest snapshot. Require one successful commit, no pending change and full verification after remount. Repeat for overwrite at both speeds. Do not coalesce ordered data. Test reset with RAM only and verify the application reports pending work as volatile.

### SD-19 · Create-only files and reservations · P0 · Review

1. Use RAM FAT12, FAT16 and FAT32 media with one and two FATs. Vary cluster sizes, device allocation unit reports (including zero), free space, fragmentation and write protection. Reject erase requests in the device. Call `f_open_preallocated` with 1, 511, 512, 513 bytes and sizes just below, at and above a cluster boundary. An unused name with sufficient contiguous space must open at EOF zero. Require a consecutive chain rounded to clusters, no card erase, no reads of unwritten bytes and no seek beyond EOF.
2. Write, flush, seek back, overwrite and verify the result independently. Exercise exact capacity and one byte beyond. Check the returned byte count, errors and logical length. Close and remount. Verify the data and the next free cluster. Reopen with `r+` and separately test the legacy decimal size suffix on an intact reservation. Reject invalid, zero or overflowing suffixes before truncation. Exercise partial overwrite near the FAT file size limit with sparse backing.
3. Occupy alternate clusters. When no run fits, require no new directory entry or lost space. On known healthy fragmented media create with `wx`, `w+x` and `wx+` and verify normal growth across separate runs. Try existing names, case variants, long names spanning directory clusters, matching short aliases and more than nine similar prefixes. Verify the original data, open handle locks, neighbors, free count and both FAT copies after remount.
4. Inject a delayed write failure before same-handle read, rewind, truncate and flush. Never publish an unconfirmed extension. After a successful truncate, fail a later write and check the released tail and last committed length. Exercise a full directory and failure during metadata I/O on independent copies. Stop on ambiguous errors and inspect the resulting volume offline.
5. Mount valid and undersized FATs on unpartitioned media and on MBR partitions. Include layouts where the last FAT12 entry shares a byte. A valid volume must support the last two data clusters. Reject a partition extending past the device, a volume extending past its partition, too few FAT entries or an invalid FAT32 root before writing.

### SD-20 · Ordinary 512-byte reads · P1 · Review and Bench

1. With SD-15 safeguards alternate baseline and candidate ordinary reads on the same extent in one boot. Record at least seven passes per driver and speed. Compare median and tail latency, aggregate throughput, CRC and sync. Time command setup and the wait for the first FIFO data separately in additional instrumented runs.
2. On the first SD-16 WAV file, alternate plain `r`, a 4 KiB `DOSFSBufferedReader` and `rS`. Issue 4,096 reads of 512 bytes per pass. Rotate the order for three passes each. Require CRC-32 527,027,528, no short reads and successful close. Compare wall time and I/O time, including close. Measure worst refill as well as median latency.
3. Compare seeks at 0, 675, 44, 8,191, 20,000, 20,002, 1,024, six bytes before EOF and EOF against an independent ordinary handle. On simulated media cover every sector offset, fragmented files, read-only media, offsets above 2 GiB and interleaving with another writer. Assert alignment of direct transfers. Inject failed and short refills. Return only previously verified bytes and keep the error visible.

### SD-21 · File preparation under playback load · P0 · Bench

1. Apply SD-16 safeguards and controls. Compare growth, overwrite, a new 16 MiB reservation kept open, overwrite of that file, and a reservation closed while empty and reopened with `r+`. Check initial EOF and flush before playback. Record preparation separately. With the verified file present, a second reservation or exclusive create must fail without changing its contents.
2. Use two voices and 4 KiB writes with a refill request after unlocking. Keep the 512-sample setting for the first series. Only if RAM permits, repeat with larger buffers and record the cost for every player slot. Test deferred saves separately. Count missed samples per voice and check the SAI and DMA counters independently.
3. Remount and verify each generation. Repeat at both V3 speeds, across card models and on SPI where applicable. Log the first and longest write, longest read and run-to-run variation. Any missing sample fails that combination. Complete SD-16 cleanup and recovery. No passing run establishes a deadline for other cards.

### SD-22 · Delayed transport failure during a lookup · P0 · Review

1. Seed two sectors with a recognizable old pattern in a RAM device. Reserve a file over them. Flush the first sector of new data and start a second write with deferred completion. Trigger the stop from a different file's directory lookup.
2. Fail the SPI stop or ready wait, SDMMC stop command, or subsequent status query. Also return a generic card error with a working transport. Let the device recover and the metadata read retry successfully. Require the original file to retain its first error. Check the transport still returns the fault for recovery and drops the completed owner.
3. Check error, flush and close, then remount. Only the first sector may be visible. Repeat with a previously failed writer, no owner, write protection, ECC and clean status. Preserve existing status routing. Never inject these faults on a physical card.

### SD-23 · WAV reads during an SD lock · P0 · Review and bench

1. On a RAM volume, use known bytes and cache sizes of one, three, eight and 32 sectors. Interrupt each prefetch before publication. Read across wrap, seek within and outside the window, then inject a short read or error. Expect only confirmed bytes, no filesystem calls from `readCached`, and no cursor movement on a cache miss. Check EOF including a partial final sector.
2. With the [paired ProffieOS revision](https://github.com/boikonur/ProffieOS/tree/bcde175a0369bcf9f3f7dcce697758de347b24e0), count DMA calls, requested and returned samples per player, and bytes read by the locked decoder. Use two known, quiet mono 44.1 kHz 16-bit streams, seven slots and stock 512-sample rings. Repeat SD-21 growth, overwrite and reservation tests at both supported speeds. Check each decoded input against its file offset. No unexpected short read, duplicate frame, missing sample or DMA error is acceptable for the recorded workload.
3. On an approved scratch card, deliberately hold the foreground lock for another 120 ms twice during the reopened reservation run, with interrupts running. Separate the injected duration from natural timing. Simulate nested locks, a full PendSV queue, stops during normal and cached reads, a third voice, stereo and delays beyond available data. Expect no locked decoder file I/O, release after a stop, retry after a refused enqueue, and ordered recovery even when the cache runs out. Record each limit. Remount, compare the scratch file, then verify and remove test data as in SD-21.

### SD-24 · Deferred global settings · P0 · Review and bench

1. In a disposable build redirect both global settings names to new scratch paths. Enable `SAVE_VOLUME`. Establish a clean restore and play two voices. Change volume 4,096 times, polling the normal save path. Hold an SD lock when playback stops and poll again. Require the previous iteration and both files to remain unchanged while busy.
2. Unlock and poll at idle. Expect one successful generation with the final value. Remount and validate header, checksum and restored value. Repeat for the alternate slot. Verify both before cleanup. On simulated media also revert a change, swap volumes, delay a mount, and hold USB ownership. No stale change may reach another volume.
3. Simulate inaccessible slots, short headers and payloads, and failed seeks, writes, flushes and closes with and without buffered output. A failed operation must preserve the last good copy. Require no automatic retry loop after an ambiguous failure. Restore from known good data, retry explicitly and check the new generation. Test missing and obsolete preset files, a corrupt source, and failed initialization. Require bounded attempts and safe fallback.

### SD-25 · Shared storage and interrupted refills · P0 · Review

1. On a RAM device bind independent, aligned slices of one, three, six, seven and 24 sectors. Fill with distinct offset-dependent bytes. Reject null, misaligned, fractional-sector and oversized ranges without disturbing the current window. Repeat near the maximum FAT file size.
2. Seek both inside and outside the current range. Rebind at a partially consumed sector with and without changing the address. Expect the same logical cursor, no I/O from bind and a deferred seek only when necessary. Inject a seek failure, a short read and an interrupted refill before publication. Never return bytes from a previous owner. A cache miss must preserve the cursor.
3. Exercise 512, 1,024 and 2,048 byte refill thresholds, wrap and EOF. Expect one bounded transfer per prefetch call, a 2 KiB maximum on ordinary external reader refills and the existing 4 KiB maximum on fixed readers. The interrupt consumer may interrupt only prefetch. Verify all bytes and check for writes outside the bound slice.

### SD-26 · Two to seven concurrent players · P0 · Review and bench

1. Build the [shared-pool application](https://github.com/boikonur/ProffieOS/tree/bcde175a0369bcf9f3f7dcce697758de347b24e0) and follow SD-23 with seven separate quiet mono PCM files, staggered starts and 512-sample rings. Use files long enough to outlast the slowest write. Count samples requested and delivered, missing samples and the longest gap **per voice**. Compare input data with file offsets. Reject any pass that reaches EOF early.
2. At both supported V3 clocks run two seven-voice playback controls. Grow a new 16 MiB scratch file with three active voices. Overwrite with four, five, six and seven voices in turn. Repeat growth and a reservation with seven. Use 4 KiB writes. Remount and verify the full pattern and checksum after each pass. Record file preparation, request and close times separately. Require no lost samples, decoder I/O under lock, queue failures, DMA errors or changed data for the tested workload.
3. Before playback, reserve then reopen an empty file. Add two measured waits at 1 and 10 MiB under the foreground lock with interrupts running. Use 20 ms at seven voices, 45 ms at four and 120 ms at two. Report these separately from natural stalls. Repeat SD-24 with seven voices, verify scratch files before removal and check the original free space, inventory and FATs.
4. In simulation compare 16, 20, 22 and 24 KiB budgets across mono and stereo, varying clip offsets. Drop from seven to two voices and lock immediately. Expect both survivors to recover their larger shares and preserve byte order. Add the other voices back. Include very long stalls to verify orderly recovery beyond capacity, fixed overrides, disabled caching, older cores, fragmented volumes and SPI builds. Measure memory on the final configuration.

### SD-27 · Waiting for submitted writes · P0 · Review

1. On a RAM device submit a 4 KiB aligned write to an ordinary file. Under the same exclusive SD lock call `f_wait_write` before the next read. Repeat with sequential and random modes and an open reservation. Require a blocking device sync, unchanged file offset and length, and no new data or metadata writes during the wait. Repeat with a partial sector. Flush, close, remount and verify the bytes.
2. Repeat SD-22 with the second write still pending. Deliver a file error during a successful device sync, then separately fail the sync. Require the wait, file status and close to report failure. Preserve the first error on repeated waits. Remount the reservation and verify only the previously flushed length is visible.
3. Reject a closed or read-only handle without device I/O. Simulate a removed volume and verify the wait never mounts it. At the Arduino interface, overrun a reservation by one byte. Confirm a short count and a false `waitWrite()` result even if the device sync succeeds. Repeat with a delayed error after a full count. Check `getWriteError()` on the same File after close.

### SD-28 · Stable seven-voice playback across long writes · P0 · Review and bench

1. Use [the paired ProffieOS build](https://github.com/boikonur/ProffieOS/blob/bf1e8c0433df37a6180a043fbd98dcea3497a8c3/SD_AUDIO.md) and the seven-file setup from SD-26. Keep the 24 KiB WAV pool, 512-sample rings and 44-sample callbacks. Record linked static RAM with the same configuration and compiler before and after the change. Verify the default build has no additional static RAM or dynamically allocated reserve.
2. With the original per-voice read-ahead, reproduce starvation by adding 138,550 µs under the foreground lock at 1 and 10 MiB. Keep interrupts enabled. Repeat with delayed write status collected before unlock. Record missed samples on each voice in both controls. Report added waits separately from device time.
3. Start the mixed reserve once during stable playback. Poll `TryLock()` with a deadline for each aligned 4 KiB chunk, yielding to playback on refusal. Verify unchanged offsets and zero writes on refusal. Require a full count and successful `f_wait_write` before releasing each acquired lock. Check the final flush and close. End the reserve on every exit. Check its drain and normal playback afterward.
4. At 24 and 48 MHz repeat 16 MiB growth and overwrite with no added holds. Repeat the preallocated reopened case with two 138,550 µs holds, then two 155,000 µs holds. Require no missing samples, mixer underflows, queue failures, locked decoder reads, DMA errors or changed data. Compare queued and emitted blocks in order and verify each remounted file. Measure preparation, active transmit, card programming, retries and recovery separately. Do not equate aggregate missing voice samples with elapsed silence.
5. On the host compare every mixed block with a direct mixer over staggered starts. Include short files, EOF, slow reads, repeated bursts, drain before full, nested locks, shutdown and waits beyond capacity. Expect bounded refusal or observable shortfalls beyond capacity. No stale samples, incorrect offsets or ownership leaks are permitted. Test fixed slots, disabled read-ahead, older cores, filter and line-output builds.
6. Verify automatic saves using SD-24. Inspect and remove only verified scratch files, compare free space, root inventory and FATs and restore firmware as in SD-26. Repeat with different media and fragmented files.

### SD-29 · Response during sustained transfers · P0 · Review and bench

1. Use the paired build from SD-28. Feed seven independent WAVs, a beeper and speech to the mixer. Compare emitted samples against a direct mix with the same WAV timeline and output-time inputs. Include all-positive and all-negative peaks, odd block addresses, wrap, partial reads and EOF. Check the full signed range, packed block boundaries, both queue indices, compressor state, peaks and underflows.
2. On the V3, write 16 MiB in aligned 4 KiB requests with all seven WAVs playing. After acquiring the lock for every 1 MiB boundary, mute the master for one callback, then restore it. Use non-silent test signals. Verify silence on the very next generated block, audio on the following block and no delayed echo of the mute. Measure the mixer call and request-to-block times with a cycle counter. Measure command dispatch and physical sound separately if needed.
3. Inject a single player volume change at different queue depths. Count earlier blocks that play before the change. Require that count to match the queued depth and never exceed 151 on the shorter path or 155 on the longer path. A change to master gain, beeper or speech must bypass this queue. Include the synthesis time of the source when interpreting results.
4. Repeat SD-28 growth, overwrite, added waits, remount and cleanup. Require at least 150 queued blocks (154 on the longer path) and 396 samples in each playing ring at the readiness check. Interrupt preparation with a slow read, loss of mount or USB handoff. Require refusal without writing if the recheck fails. Simulate larger stalls and slow refills, including after drain. Record each failure phase and verify recovery.
5. Compare linked RAM and interrupt frames before and after the change with the API retained. Confirm a single 24 KiB WAV pool, stock rings and one shared accumulator on both the reserve and direct paths. Repeat with the normal build and check V1 and V2.

### SD-30 · WAV coverage and adjacent writes · P0 · Review and bench

1. On a simulated volume, compare `cachedBytes()` with the unread window across prefetch, wrap, failed refill, seek, rebind, EOF and close. Expect no I/O or cursor movement. Vary WAV data offsets, truncated chunks, odd metadata and sample rate. Count only complete playable requests. Check every possible seven-input sum in all 44 positions against direct playback, including both signed extremes.
2. Use SD-29 with the matched core, then an earlier core and stereo files. Check the shorter queue only starts with supported native mono input. Verify the 24 KiB pool and 512-sample rings. On the short path, require coverage of 167 blocks per voice before the first write and 168 before the second, with at most three voices below 171. Reject nested, unmounted, draining and insufficient-coverage continuations.
3. At both V3 speeds compare identical 16 MiB workloads with single and paired 4 KiB requests. Run growth, overwrite and reopened reservations. Add separate pairs of 138.55 and 155 ms holds. Record preparation, admission, transfer, completion, startup and drain times. Report the full wall rate. Include holds on a second chunk in simulation. Verify all seven voices through recovery, and compare every file after remount before removing only owned files.
4. Inject first- and second-chunk short counts, delayed errors and removal on simulated FAT media. Collect completion before unlock on every acquired path. Confirm one unlock, no retry at an uncertain offset and no success on error. Test a reported failure with correct bytes, then one with unchanged length and damaged bytes. Sweep read delays and larger holds until failures appear. Report those limits separately from hardware results.

### SD-31 · Last physical sector on SDMMC · P0 · Simulation and bench

1. Simulate SDSC with 512, 1,024 and 2,048-byte native blocks, SDHC and SDXC. Derive the last 512-byte address from the CSD after reset. Include the maximum address 0xffffffff. Check byte addressing on SDSC and sector addressing on SDHC and SDXC. A zero-length request issues no command. A request past capacity must fail without writing data, including when adding its length would wrap.
2. Submit a single sector at the last address with and without a deferred owner. Require CMD24 and a checked completion. Repeat with a longer request ending there. Expect CMD25 only for the prefix, CMD12 and checked completion, then CMD24 at the last address with the correct data pointer. Include a prior open CMD25 from the same owner, an owner change and a prior stop awaiting status. Check ordinary interior writes keep their existing batching.
3. Inject CMD12 and CMD13 errors, write protection, ECC and partial CRC retries. Verify no last-sector write follows a failed prefix. Bound ACMD22 progress to the prefix. Inject a real range error on the final CMD24 and require failure. Check delayed status goes to the owning file. Simulate a previous CMD12 that leaves CMD13 pending. If the next lock reports a failure for the same file, require zero new data commands, including for nonterminal writes. A different file can continue after a file-specific error. No range bit may be discarded.
4. On a backed-up V3 card use an exclusively created, preallocated scratch file. Never write directly to a physical address on a mounted volume. Use a command trace to confirm the allocator placed the final file block at the physical end. If placement differs, record the case as uncovered. With seven active WAVs, exercise both SD clocks and ordinary and sequential modes. Check the completion result, flush, close, remount and compare every byte. Verify the file again before removal and recheck the original volume inventory.

## Arduino interfaces

| ID and priority | Setup and procedure | Expected observation |
| --- | --- | --- |
| IO-01 · P0 · Review | Run CDC flush in thread and polling contexts with an empty endpoint in INIT, READY, SUSPENDED and RESET. Repeat with a busy READY endpoint. On first yield or poll, complete it, suspend it or reset it. | Empty or unavailable endpoints return without waiting for reconnection. Busy READY drains on completion. State loss exits the wait. Record yield or poll counts. A return during disconnect does not certify delivery. |
| IO-02 · P1 · Review | Force the first asynchronous CDC submit to reject a nonempty buffer. Inspect busy, callback and queued pointer before retrying with a successful submission and completion. Repeat for WebUSB when enabled. | The rejected submission returns false, retains no buffer, emits no completion and leaves the device available. The next accepted write completes once. |
| IO-03 · P0 · Review | Call hardware serial flush before begin, send a known packet while READY and call flush, then end twice. Exercise both priority branches. | Inactive calls return. The active transfer finishes before flush returns. Capture final byte and state. |
| IO-04 · P1 · CI and review | Compare the first, last, invalid and unavailable pins with the [routing table](README.md#pin-evidence). Exercise digital, analog, interrupt and PWM lookup. | Valid routes use the intended peripheral. Invalid values never touch an unrelated pad. Record variant and index. Check external signals separately in HW-05. |
| IO-05 · P1 · Review | Use two 512-byte DMA buffers with ascending sample values at 8, 16 and 32 bits. Peek twice, read one sample, take unequal chunks and compare against a fresh full read. Reject enable once for each begin overload, then retry. | Both peeks match the first sample. Reads follow input order without gaps or repeats across the buffer switch. Failed enable returns zero and permits retry. Save the first mismatch and byte offset. |
| IO-06 · P1 · Review | Exchange 0x1234 through SPI with both the legacy setter and transaction settings. Capture bytes and per-byte bit order in both modes. Try zero bytes with marked buffers. | MSB-first sends 12 then 34 hex. LSB-first sends 34 then 12 with bits reversed on the wire. Receive reconstructs the original word on loopback. Zero length clocks no data and leaves buffers unchanged. |
| IO-07 · P1 · Review | Address Wire as a peripheral. In onRequest write 0x5A then a two-byte buffer 0x11, 0x22. Repeat with an empty handler and no handler. Repeat the original request. | Writes accept one and two bytes. Controller sees 5A 11 22 in order. Empty requests return a defined fill byte without stale data. Subsequent requests still work. Record transmitted bytes and lengths. |
| IO-08 · P1 · Review | Construct nine Servo objects. Read before attachment, try equal limits and an invalid pin, then use an ordinary channel. Detach an earlier slot and inspect the next scheduled width. | Default valid channel reads 1500 microseconds. The ninth is unattached, reads zero and cannot affect other slots. Bad ranges fail. Scheduling uses the attached channel's own width. Keep table and pulse trace. |
| IO-09 · P1 · Review | Compile a CDC+HID sketch referencing F8, F9 and F10. Check the Arduino key constants, then inspect the report with a synthetic host. | All compile. F9 lies between F8 and F10 and maps to HID usage 0x42. Save compiler log and report. |
| IO-10 · P1 · Review | Build V3 with CDC+WebUSB. Inspect the returned URL descriptor first with the default, then call the landing page macro at file scope after loop with scheme 1 and text example.org/path. | The override compiles directly in the sketch. Descriptor length is 19 for the override, type 3, scheme 1. The payload excludes the scheme and NUL. The default omits the scheme too. Verify the bytes, including the first three fields. |
| IO-11 · P1 · Review | Build a standalone C++ sketch that edits an Arduino String without using Serial. Trim tabs and spaces around text and a whitespace-only string. Remove one character at offset 2 in abXcdefgh. Replace both occurrences of abc in abcXdefghabcijklm with !. Evaluate max on 2 and 9 in both orders, then on -2 and -3. | The link resolves the platform heap implementation without sketch stubs. Trim preserves the text and empties the blank input. The other results are abcdefgh and !Xdefgh!ijklm with matching length and terminator. The maxima are 9, 9 and -2. |

### IO-12 · CDC and WebUSB buffer lifetime · P0 · Review

Use a linked sketch that exercises both the ordinary write and the asynchronous overload with distinct release counters. Use the actual USB interrupt handler and PendSV dispatcher with simulated endpoint registers and packet memory. Start with a configured host and asserted DTR. Repeat independently for CDC and WebUSB, then with both active.

1. Queue a numbered 391-byte asynchronous buffer behind 1, 63, 64, 128 and 256 ordinary bytes. Also test the direct asynchronous path. Suspend before the first completion, then at each packet boundary. Modify the borrowed bytes as soon as the callback fires. Resume, acknowledge the remaining packets and drain PendSV.
2. Expect the ring bytes first, then the original bytes in order. Suspend alone must never release the buffer. Require exactly one release, no read after release, and a successful second write. An immediate rejection must produce no callback.
3. Repeat with a bus reset instead of resume. Leave one unsent byte and unread input in separate runs. Require one release for each accepted write, no old input or unsent output after enumeration, and a working new transfer. Repeat with end during suspend, then begin. A previously staged packet may still complete on the same connection. No code may subsequently read the caller's buffer.
4. Force a rejected queued submission, delay callback dispatch and then fill the PendSV queue. Check that release still occurs once and that the caller's interrupt mask is unchanged. Record the callback context, packet sequence, first divergent offset and final busy state. A release permits memory reuse. It cannot certify delivery.

### IO-13 · Wake, reset and serial close · P0 · Review

1. Start in default, addressed and configured states. Suspend twice and wake once. Require restoration of the original state. A wake without suspend must leave the state unchanged. Pair wake with bus reset and require a fresh default state. Check FSUSP is set before clearing SUSP.
2. With the device configured, keep VBUS high through 16 timer checks with no frames. Expect no disconnect. Lower VBUS and require teardown. Repeat the no-frame test on a device which has never configured and verify the enumeration timeout still works.
3. For each data direction, deliver a completion in the wake interrupt and again one interrupt before wake. Preserve the final packet once and allow the next transfer. Deliver two OUT packets before the first line-control request and verify both can be read.
4. Drop DTR with an active transfer and stop host reads. Flush must return without releasing a borrowed buffer. Reopen, drain and repeat 32 times. Check end while closed and a host that never asserted DTR. For the latter, a pending completion must still be serviced by flush. Save state, callback and endpoint transitions.

### IO-14 · USB packet boundaries · P0 · Review

For byte counts 0 through 64, exercise both packet-memory copy directions on aligned and odd application addresses. Place guard bytes on both sides and trace reads from the source. Require an exact payload, no source read beyond its end, no writes beyond the destination and halfword accesses to packet memory. Only the unused high byte of the final packet-memory halfword may be padded. Save the length, alignment and address for any discrepancy.

Also test how the host knows a CDC write has ended. A byte-for-byte comparison after the next reply can miss a stalled read.

1. With the Windows serial port open, request one length byte and a numbered payload of 0 through 64 bytes. Read the reply on its own with a one-second deadline. Repeat three times. If a read stalls, send one small follow-up and record whether it releases the missing bytes. A 63-byte payload produces exactly 64 bytes on the wire.
2. With linked code, send 1, 63, 64, 65, 127, 128, 129, 191, 192, 193, 255 and 256 bytes through both ordinary and asynchronous writes. At a full final CDC packet require one zero-length packet and exactly one release after acknowledgement. Require no extra packet between chunks of a longer transfer, after a short final packet or on WebUSB.
3. Suspend during the zero-length packet, complete it during suspend and resume. Repeat with reset, DTR close and reopen, and another write queued behind the terminator. Check callback count, readiness and all bytes of the next message. No case should depend on sending an unrelated follow-up.

For a V3 bench replay, verify the original image with two complete reads and arm a recovery watchdog. Use the same transfer sizes as IO-12. For injected suspend, hold only the USB IRQ around the handler calls. Keep supervisor calls available for the VBUS timer. Require no release during a 6.8-second pause. Repeat 32 port closes, then five device detachments during a pending transfer with unread input. Check host port removal and return, monotonic board uptime, release counts and the first clean reply. Record naturally observed bus suspend separately. Restore the original image and compare the entire flash.

### IO-15 · Wire peripheral receive · P0 · Review

1. Start Wire at a test peripheral address with onReceive recording count, status and bytes, and onRequest replying 5A 11 22 in hex. Feed an ascending sequence including lengths 0, 1, 15, 16, 17, 31, 32, 33, 63, 64, 65, 255, 256 and 257. End by STOP, repeated write or repeated read. Supply the final RXNE separately and together with the end flag. Repeat via polling and the event interrupt.
2. Require one receive callback per message, including exactly 32 bytes at capacity. For longer messages retain the first 32 and require Wire.status() to return 4 inside onReceive. The controller may see ACK for discarded bytes. Verify one RXDR read per byte and no buffer overrun. Require the exact three-byte reply on a repeated read.
3. Follow every case with a distinct five-byte write. Expect all five new bytes and status zero. Repeat with a lower-level streaming client supplying successive 16-byte buffers. Expect every byte across refills. Preserve the callback trace and first discrepancy, then discard the fixture.

## Watchdog recovery

### WDT-01 · Menu and linkage · P1 · CI and review

1. List each board's settings in Arduino CLI and inspect **Tools → Watchdog** in the IDE. Disabled comes first, followed by 4, 8, 16 and 32 seconds. Confirm a saved choice survives reopening the board.
2. The runner checks the definitions, the implicit and explicit off states, each timeout across the matrix and a V3 ProffieOS build with 8 seconds. Inspect the map for `core.a(stm32l4_iwdg.c.o)` on both MCU families with automatic monitoring enabled. Compare the automatic and default firmware sizes.

### WDT-02 · Driver boundaries and clock · P0 · CI

1. Run [check_watchdog.py](check_watchdog.py) through the matrix. Exercise zero, one millisecond, prescaler boundaries, fractional ticks, 32000 ms and overflow inputs through the Arduino API. Expect clamping, upward rounding and a reload no greater than 4095.
2. Model the initial pending status seen on V3. Require the start key before the first poll, the unlock and writes after the old updates clear, and a reload only after the new updates clear. Force stuck flags in each wait. Require −1, bounded return and no reload. Check both incoming interrupt masks and allow interrupts during the waits when originally enabled.
3. Keep LSIRDY high and release a temporary LSI reference after starting the watchdog. The clock request must stay active and the call must return.

### WDT-03 · Foreground progress and ownership · P0 · CI

Trace the linked main loop. With automatic monitoring enabled, require a single start after setup and one refresh after each completed callback. Inject a nonreturning loop and a nonreturning callback separately. Neither may refresh while stalled. With monitoring disabled, expect no automatic register writes. Exercise manual enable in setup and during the first loop. Only the sketch may service the watchdog thereafter. A failed automatic configuration must never be treated as a successful start.

### WDT-04 · Baseline and slow setup · P0 · Bench

1. Follow the [bench preconditions](STRATEGY.md#evidence-and-ownership). Record the original version, state and selected board. Confirm the ROM identity and geometry. Save two identical full flash reads and verify a restorable full image including the boot stub. Check page padding and the EEPROM reservation. Keep backups private.
2. Build only [WatchdogBench](bench/WatchdogBench/WatchdogBench.ino) for the identified board with `usb=cdc,dosfs=none,speed=80,opt=os,pclk=2`. It has no blade, audio or file operations. Inspect the image as in IMG-01. Begin with `watchdog=off`. Use a 115200 baud terminal and send individual characters once. No test repeats automatically.
3. Wait for setup (selected duration plus 1.5 s, or 5.5 s when disabled). Send `?`. Record timeout, reset cause, initial and current status, prescaler, reload and uptime. With monitoring off, `L` must return after 8 s with advancing uptime. With each timeout on, slow setup must finish and current status must be zero. At 4 seconds check for normal operation over at least two intervals.

### WDT-05 · Stall and restart · P0 · Bench

Repeat `L` at each timeout. At 4 seconds also try `S` and `I`, one case per reboot. Time from command to USB loss. After re-enumeration wait for slow setup and send `?` again. Require new uptime, cause 3 (`RESET_WATCHDOG`) and the same configured timeout. A software reset or a missing serial reply alone fails this case. Confirm the board stays up until the next deliberate stall.

| Command | Injected condition | Expected result |
| --- | --- | --- |
| `L` | Delay twice the nominal interval in the main loop, interrupts running | Reset near the chosen interval. PR = 3, 4, 5 or 6 for 4, 8, 16 or 32 s. RLR = 3999. |
| `S` | Delay in the serial callback | Same reset even though the loop body returned |
| `I` | Bounded busy wait with interrupts masked | Same reset without SysTick. Set host timeouts before sending the command. |

### WDT-06 · Manual service · P0 · Bench

At 4 seconds send `F`. Explicit refreshes every 2 seconds must let an 8-second operation return without resetting. Then send `M`. Expect status 0 from manual enable followed by a watchdog reset near 2 seconds despite a healthy loop. After reboot, verify the original 4-second selection is active again.

### WDT-07 · System workload and restoration · P0 · Bench

1. For application qualification use a separately approved board configuration and disposable media. Measure the longest loop during boot, idle clock changes, audio, SD retries and USB traffic. Compare the normal ProffieOS loop without manual feeds with an intentional long sleep such as the `shutdown` command. Record wake reason and uptime with the watchdog disabled and enabled. A watchdog reset during intended sleep fails that configuration. Choose a longer timeout or leave monitoring disabled if sleep can exceed the interval. Use explicit servicing only at real progress checkpoints.
2. After bench testing, verify the 1200-baud DFU path, restore the original firmware, read the full flash again and compare it byte for byte including reserved pages. Confirm USB reconnects, version and user settings match, and the blade is off. Report restoration separately if the application workload was skipped.

## Host and hardware procedures

### HOST-01 · DFU selection and status · P0 · CI and review

Use only the isolated fake tool described in the [runner guide](README.md#dfu-launcher-tests). Supply a path with spaces and shell metacharacters. Save the arguments and exit status.

* One matching target plus its other alternates must make one transfer at 0x08000000. Delayed detection must rescan. A missing file, two matching devices, scan failure or eleven empty scans must never transfer.
* Simulate a transfer failure after 100% progress. Expect launcher exit 7 and Arduino CLI failure with the underlying status. Scan error 9 must remain 9. Repeat normal and programmer recipes on Windows.
* Repeat manually on each launcher with copies of the three full images. Use alternate 0 and an internal flash base of 0x08000000 with 128 pages of 2 KiB for V1/V2 and 256 pages for V3. Expect exactly one download to the fake tool for each match. Swap the two flash layouts, including a V3 image that fits in 256 KiB. Remove the alternate field, move the base to 0x08010000 and remove the geometry, one change per run. Each must fail before download.
* Substitute the application-only IAP, an image shorter than 1,048 bytes, a reset vector with its Thumb bit clear, and one pointing past the stub. Try a file one byte above the payload ceiling plus the 16-byte suffix. Each must fail without a download. Restore the original and confirm one download. Delete the temporary copies. The shared USB ID and identical V1/V2 layouts cannot establish board identity.

### HOST-02 · OpenOCD argument forwarding · P1 · Review

Copy each POSIX launcher to an isolated directory and substitute a recorder for the adjacent openocd.bin. Invoke with zero arguments, the seven expanded platform arguments including a path with spaces, then ten arguments including an empty one. Expect the recorder to receive exactly the same arguments in order. Force exit 7 and check that the launcher returns 7. Never invoke the bundled programmer for this case.

### HOST-03 · Windows V3 uploader choice · P0 · Review

1. Use a disposable copy of the isolated HOST-01 fixture. Install recording executables in it under both Windows uploader names. Disable serial reset, provide a matching simulated V3 listing and keep physical boards disconnected. Capture the selected executable name and arguments.
2. Select V3 and repeat upload and programmer recipes using each Uploader option. The default **Proffie Fast** should use proffie-dfu.exe with `0x08000000:fast:leave`. **Proffie Default** should use the same executable with `0x08000000:leave`. **Original dfu-util 0.9** should use dfu-util.exe with the latter argument.
3. Remove only the fake proffie-dfu.exe from the fixture and repeat the two Proffie choices. Expect fallback to the fake dfu-util.exe without the fast flag. Restore the fake, supply a 256 KiB listing and confirm zero downloads for all three choices. Repeat with a matching target and a transfer failure. Require the exact underlying error with no second download. Save logs and discard the fixture.
4. Rate this as launcher evidence only. A successful mock cannot establish speed, flash contents or recovery. Verify those separately under HW-02 on authorized hardware.

### Bench cases · Manual only

Record firmware hash, external observation and restoration for each run. Use the preconditions in the [strategy](STRATEGY.md). Stop at the first discrepancy and retain the failing setup for diagnosis.

| ID and priority | Setup and steps | Pass criteria and cleanup |
| --- | --- | --- |
| HW-01 · P0 | Independently identify the PCB and intended image. On an approved spare, check cold boot three times, enter standby with a retained sentinel and wake using the configured source. | Each boot reaches the expected app. Wake preserves the sentinel where retention is configured. Record reset cause and restore the known-good image. |
| HW-02 · P0 | Connect only the identified board. Confirm normal CDC enumeration, perform a 1200-baud reset, verify DFU identity and exercise approved full-image recovery. Suspend, resume, unplug and reconnect while sending numbered packets. | Correct device returns to the application, communication resumes and no wait requires a power cycle. Record packet gaps and verify full-image readback where available. Restore firmware and host settings. |
| HW-03 · P0 | On a dedicated EEPROM fixture, validate the map first. Save the initial contents. Write distinct patterns to the first and last byte, cycle power, then cross a bank rollover. | Values persist, neighboring flash and application remain unchanged. Preserve before and after comparisons and restore the initial contents. |
| HW-04 · P0 | Use a known-good disposable card and a second model. Hash a 16 MiB pattern. Read it ten times, then write and verify a separate copy. Repeat after USB mass-storage handoff and safe eject. Run the board-specific sample audio workload. | All hashes match. No hang or unexpected remount. Record latency, dropouts, card and measured clock. Exercise 24 MHz and confirmed 48 MHz on V3. Restore the original media image. |
| HW-05 · P1 | With external loads disconnected, observe button, motion interrupt, I²C, available status LED and affected buses using independent capture. Check RTC progression over 60 seconds and one alarm wake. | Only intended pads change. Compare bus order and levels with IO-04 through IO-08. Record RTC elapsed time against a reference and one alarm event. Remove fixtures and restore the previous settings. |
