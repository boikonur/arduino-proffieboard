# Proffieboard technical guide

[Back to the upload guide](README.md)

## Board details

| Board | MCU | SD card setting for ProffieOS |
| --- | --- | --- |
| Proffieboard V1 | STM32L433CC | SPI |
| Proffieboard V2 | STM32L433CC | SPI |
| Proffieboard V3 | STM32L452RE | SDIO High Speed (`dosfs=sdmmc1`) |

Sketches can use `PROFFIEBOARD_VERSION` (1, 2 or 3) or the board-specific
`ARDUINO_PROFFIEBOARD_V1`, `ARDUINO_PROFFIEBOARD_V2` and `ARDUINO_PROFFIEBOARD_V3` macros.

The Windows x64 [proffie-dfu.exe](tools/windows/proffie-dfu.exe) is built from
[dfu-util f9a537c](https://sourceforge.net/p/dfu-util/dfu-util/ci/f9a537c93935d9d536b5ea29b54a226160b2b111/tree/)
with [libusb 1.0.29](https://github.com/libusb/libusb/tree/v1.0.29).

## Using this fork

1. Place this checkout under `hardware/profezzorn/stm32l4` in your Arduino sketchbook.
2. Select an installed xPack Arm GCC toolchain. The [workflow](.github/workflows/proffieboard.yml) pins 15.2.1 for reproducible comparisons.
3. Restart the Arduino IDE and select your board. The SD settings in the table are the defaults for new selections.

On V3 the driver requests high speed and checks the card's CMD6 response before
switching to 48 MHz. Select SDIO Default Speed (`dosfs=sdmmc`) to keep the clock
at 24 MHz. The saved `sdspi` option also uses standard-speed SDIO on V3.

## Watchdog

The board option `watchdog=off` (default), `4s`, `8s`, `16s` or `32s` sets
`PROFFIEBOARD_WATCHDOG_MS` to 0, 4000, 8000, 16000 or 32000. For example, append
`watchdog=8s` to the board options in an Arduino CLI build. The selection takes effect
when the resulting firmware runs. The core leaves option bytes and the boot stub alone.

Automatic mode starts the independent watchdog (IWDG) after `setup()` returns. It refreshes
once per completed `loop()` and serial dispatch. A stuck callback, blocked transfer or long
`delay()` can cause a restart even when interrupts still run. A hang in `setup()` is outside
this coverage. A task that fails while the main loop keeps returning needs its own health checks.
The same selection applies after a reset, so a persistent stall can cause repeated restarts.
Check `STM32.resetCause() == RESET_WATCHDOG` during startup for an ordinary watchdog reset.

The [STM32L4 IWDG driver notes](https://github.com/STMicroelectronics/stm32l4xx-hal-driver/blob/master/Src/stm32l4xx_hal_iwdg.c)
describe the independent oscillator and low-power behavior. Times are nominal at 32 kHz.
Allow margin for clock variation, SD retries and deliberate sleeps. The watchdog can keep
running in Stop and Standby. A reset during a write can lose data. Verify recovery with
disposable media before enabling the option on a working saber.

For manual control, call `STM32.wdtEnable(timeout_ms)` in foreground code. This takes over
from automatic servicing, even when called in `setup()`. The argument is clamped to 1–32000 ms.
**Passing zero requests 1 ms.** The function now returns `int` (previously `void`).
Check for 0 on success or −1 on a register synchronization timeout. Once started, the
watchdog can still reset the MCU after an error. Call `STM32.wdtReset()` after useful work
to reload the counter. This call alone leaves automatic servicing enabled.

The driver starts the watchdog clock before waiting for pending updates, then programs
the smallest prescaler that fits a 12-bit reload. It rounds fractional ticks upward,
restores the caller's interrupt mask and waits for synchronization before the first reload.
Both waits are bounded without a SysTick dependency. See the [qualification cases](tests/CASES.md#watchdog-recovery).

## DFU target checks

Connect only the intended board. The launchers require a single DFU target with explicit alternate 0
and internal flash at 0x08000000. They compare the reported 2 KiB page count with the full image's
initial stack pointer and check its size and reset vector. The USB ID is shared, and V1 and V2 have
the same geometry. Confirm the physical version independently.

Use the full DFU file. An IAP omits the first 1 KiB. Rebuild older V3 images with the L452 boot stub.
If a layout is rejected, record the listing and check the MCU and board selection before retrying.
A completed progress bar alone cannot confirm the transfer. Check the final exit status.

## USB and Wire behavior

An accepted asynchronous CDC or WebUSB write borrows its buffer until the release callback.
Suspend pauses the transfer. Resume continues in order. Reset, end or a rejected follow-up
submission can cancel it. A release lets you reuse the memory even if delivery was interrupted.
An immediately rejected request has no callback. Use short, interrupt-safe callbacks.
They normally run via PendSV and can run directly when its queue is full.

Flush stops waiting when the bus suspends, the session resets or the host drops DTR.
It does not cancel the buffer. A host that holds DTR high and stops reading can still block
a synchronous flush. Closing the terminal alone is different from resetting the USB connection.
A USB reset discards unread input and unsent output from the previous session.

A Wire peripheral receives up to 32 bytes per message. Read Wire.status() inside onReceive.
A longer message returns the first 32 bytes and status 4. Extra bytes are drained and may
still be acknowledged on the bus. The next address match clears the status.
See [IO-12 through IO-15](tests/CASES.md) for reproduction and expected behavior.

## SD cards and file I/O

Use `FSInfo64 space;` and check `DOSFS.info64(space)` before reading
`space.totalBytes` or `space.usedBytes`. The original `FSInfo` layout is
unchanged. On this 32-bit target `DOSFS.info(space32)` returns false and leaves
the destination unchanged if either byte count exceeds 4,294,967,295.
Mount checks that the volume fits the device and any enclosing partition,
that the FAT can address the data area and that the FAT32 root is in range.
A capacity query can scan the whole FAT. Keep it out of the audio loop.

For a file read from start to finish, `DOSFS.open(path, "rS")` requests
sequential read-ahead. For random access use `"r"`. Time the actual workload
before switching interleaved audio streams. Check the returned byte count
on each operation. A closed file returns zero bytes from a buffered read.
`available()` stops at INT_MAX and returns zero at or past EOF.

After writing, check the byte count, call `flush()` and `close()`, then check
`getWriteError()` on the same File. A fault can surface when a delayed write
finishes. A failed operation may have changed the card. Preserve the media
and check it offline if metadata writes fail. FAT copies are updated separately.

For playback during writes, measure the longest time between successful
refills. A full buffer of 512 mono samples at 44.1 kHz covers only 11.6 ms.
On a V3, individual 16 KiB overwrites took over 40 ms on one card. A pending
write can also delay the next read. Prepare the file before playback when
possible. Defer nonessential writes while playing, or budget RAM for the
measured worst case plus margin. A larger ring costs two bytes per 16-bit
mono sample per stream. Verify missing samples as well as DMA faults.
See [write stalls and audio playback](MAINTENANCE.md#write-stalls-and-audio-playback).

For a ProffieOS writer that must share the card with the mixer, prepare the
destination file before starting playback. During playback, overwrite space
that already belongs to that file. Keep each SD lock short. Start with 4 KiB
requests and check the actual time on the target card. After releasing the
outermost lock, request a refill before taking the next lock. ProffieOS 8.10
already uses this pattern in [PlayInDir](https://github.com/profezzorn/ProffieOS/blob/3c991a7ff224b3e486402efcb9f724b517921488/sound/buffered_wav_player.h#L31-L41).
Keep the refill request outside filesystem operations and interrupt handlers.
Check final flush and close errors under the same ownership rules.

On STM32L4 the [8.10 WAV reader](https://github.com/profezzorn/ProffieOS/blob/3c991a7ff224b3e486402efcb9f724b517921488/common/lsfs.h#L365-L378)
uses ordinary reads even for OpenFast. A single prefetched stream can
continue CMD18. Alternating files or writing interrupts that stream.
The [full mixer tests](MAINTENANCE.md#full-proffieos-mixer) separate these
cases. No request size guarantees a deadline on an arbitrary SD card.

### Waiting for submitted writes

A successful block write can leave the card programming data. The next
read may have to wait for completion. To keep that wait in the foreground,
call `File::waitWrite()` immediately after `write()` while you still own the
SD lock. Call it even on a short write. Check both the byte count and the
boolean result before proceeding. A false result sets the file's sticky
`getWriteError()` flag. Stop writing on failure.

The C equivalent, `f_wait_write(file)`, returns `F_NO_ERROR` on success.
It waits for the device and checks the writer's status, including errors
delivered during the wait. A volume check alone can miss a per-file error.
Both interfaces support preallocated files. Check `DOSFS_HAS_WAIT_WRITE`
when building against older cores.

This wait can block for as long as the card takes to finish. It leaves
cached partial sectors and file metadata for the normal flush and close
path. Check those operations too. See [SD-27](tests/CASES.md#storage-fault-experiments).

### Last physical sector on V3

The SDMMC driver checks the request against the card CSD after acquiring
the card. Subtracting the start address from the last address avoids
overflow at the end of the range. If a write reaches the physical end,
the driver finishes any preceding CMD25 stream and checks status before
issuing a single CMD24 for the final sector. ACMD22 retries apply to the
prefix only. A one-sector write can follow a stream from the same file.
A failure reported to that owner while finishing the prefix prevents
the last write. If acquiring the card lock delivers a delayed
error to this same file, the driver issues no new data command for it.
The card lock remains held throughout.

This avoids leaving an open-ended write at the media boundary. CMD13
range errors still fail the operation. The end of a partition or file
alone does not select this path. SPI uses a separate transport. See
[SD-31](tests/CASES.md#storage-fault-experiments).

### Choosing when to save

For replaceable settings, [DeferredSave](libraries/DeferredSave/README.md)
keeps the newest snapshot in RAM until the application services it at idle.
Use one foreground owner per destination. Block service during playback,
other SD activity and host access. Inside the callback acquire ownership,
recheck activity, save and confirm success before releasing ownership.
A reset loses unsaved changes. Recordings, ordered writes and explicit
saves still need their own checked path.

### Preparing a file

With contiguous allocation enabled, `DOSFS.openPreallocated(path, bytes)`
and `f_open_preallocated(path, bytes)` create a new read/write file.
Prepare it before playback. The search can scan the entire FAT. It needs
consecutive free clusters and makes no card erase request. It does not
depend on a particular card allocation unit, bus clock or speed rating.

The file starts empty. The handle limits writes to the requested byte
count and rejects seeks beyond EOF. Check every count, flush and close.
A normal `r+` reopen keeps the chain but drops the handle's byte limit.
Treat the reservation as private to the application. Other filesystems
or repair tools may reclaim clusters beyond EOF. Unused sectors have
not been cleared. A reservation cannot guarantee a write deadline.

If the card is healthy but fragmented, use `DOSFS.open(path, "wx")`
for ordinary create-only growth, or `"w+x"` for read/write. A failed
open alone cannot tell an Arduino caller why the attempt failed. Stop
on uncertain I/O or metadata errors. Never retry by truncating the path.
The older comma-size syntax can issue an erase when allocating a new
chain. It requires a positive decimal size within the 32-bit file limit.

### Reading a file in small pieces

Include `<DOSFSBufferedReader.h>` and give the caller a
`DOSFSBufferedReader<4096> reader;` for forward reads that must leave the
device available between calls. Use `reader.open(path)`, check the byte
count returned by `reader.read(buffer, count)`, check `reader.error()`
and close before handing off the volume. A failed refill can leave a
short result. The reader owns an ordinary read-only handle and a buffer
of the specified size in bytes. Use a whole number of 512-byte sectors
and budget RAM for each reader. Avoid large automatic objects on a small
stack. A refill costs more than a single-sector request. For occasional
random reads, plain `"r"` avoids fetching unused sectors.

See [the measurements and limitations](MAINTENANCE.md#sd-writes-during-playback).

See [the storage cases](tests/CASES.md#storage-fault-experiments) for
fault injection on simulated media and the physical throughput procedure.

### Serving WAV data while storage is busy

The [ProffieOS integration](https://github.com/boikonur/ProffieOS/blob/6aa60f5ebc3d0e92d094bd56ebd047828ce37e67/SD_AUDIO.md)
uses this core's `DOSFS_BUFFERED_READER_PREFETCH` capability. A foreground
owner calls `prefetch()` before writing. Each call transfers at most 2 KiB
and can do nothing if there is insufficient free space or no more data.
A higher priority consumer on the same core may call `readCached(dst, n)`
during prefetch. It returns all requested bytes or zero. A miss leaves the
position unchanged. The consumer must never interrupt open, ordinary read,
seek or close. Use one producer and one consumer per reader.

The paired V3 application reserves a 24 KiB pool divided among up to
seven WAV players. Its 512-sample output rings stay in place. Earlier
cores and explicit fixed-slot settings retain separate fallback paths.
The board package alone does not allocate the pool.

With `DOSFS_BUFFERED_READER_CACHED_BYTES`, `cachedBytes()` returns unread,
published bytes at the logical cursor. Call it from the consumer or while
that consumer is paused. It returns zero on error or close. It never
advances the cursor, initiates a read or guarantees future throughput.

During stable playback, the optional write reserve stores the lossless
sum of seven WAVs. Each block stores 44 signed 19-bit sums in
105 bytes within the same 16 KiB of queue storage. The mixer prepares
at most two blocks and emits the oldest. Master gain, speech, the beeper
and compressor operate at output. Keep reactive saber actions on normal
playback. Foreground commands can still wait behind a synchronous card call.

| Playback at reserve start | Maximum WAV lead | Minimum queued at admission |
| --- | ---: | ---: |
| Cached 44.1 kHz 16-bit mono with this core | 151 blocks, 150.66 ms | 150 |
| Other supported files or prior reserve-capable core | 155 blocks, 154.65 ms | 154 |

Poll `AudioWriteReserve::TryLock()` with a deadline. Prime the readers on
mounted storage and recheck the queue and 396 samples per playing ring.
The shorter queue needs 167 blocks of coverage before a write and 168
before a continuation. Count the mixed queue, ring, decoder and published
input per voice. At most three may have fewer than 171 blocks.
This leaves refill time after a hold. On refusal retain the data and offset.
If the owner has another adjacent 4 KiB chunk in memory, a successful
`CanContinue()` allows one more write to the same file. Check both counts.
Call `f_wait_write` even after a short write and release the lock exactly
once. Verify the file on failure. End on all paths and let the queue drain.
Defer the transfer if readers cannot keep up. No fixed reserve covers all stalls.

`DOSFS_BUFFERED_READER_IS_OPEN` exposes the reader's existing handle
state via `isOpen()`. A changed external slice can encode a pending
seek using the otherwise impossible unaligned origin `UINT32_MAX`.
The empty window cannot be indexed until the seek succeeds. This saves
space for each reader without changing valid file offsets.

`DOSFS_BUFFERED_READER_EXTERNAL` provides `DOSFSExternalReader`. Supply
word-aligned, non-overlapping storage with `bind(data, bytes)` before
reading. Use a positive whole number of sectors and keep the storage
alive. A changed slice invalidates cached bytes, retains the cursor and
can require a seek on the next refill. Exclude all other access to the
affected slices while changing the layout. Never rebind while an
interrupt can consume from them.

Ordinary external reads refill at most 2 KiB per transfer. The fixed
reader retains its 4 KiB maximum. With `DOSFS_BUFFERED_READER_MINIMUM`,
`prefetch(minimum)` returns without reading until enough whole sectors
are free. The threshold is capped
at the smaller of the slice and 2 KiB. Wrap and EOF can shorten a read.
The paired application uses one turn per voice in each bounded pass.
The time that fits in RAM depends on stream count, format and available
bytes. Verify [SD-25 and SD-26](tests/CASES.md#storage-fault-experiments)
on representative media. Do not select timing by card brand.

## Editing a driver

Edit the C file in [cores/stm32l4/system](cores/stm32l4/system), such as
[stm32l4_iwdg.c](cores/stm32l4/system/stm32l4_iwdg.c), then compile the sketch in Arduino.
Public driver headers stay in [system/STM32L4xx/Include](system/STM32L4xx/Include).
Arduino compiles the drivers, boot stub, assembly startup and [CMSIS-DSP](system/CMSIS/README.md)
with the sketch toolchain. V1 and V2 select STM32L433. V3 selects STM32L452.

The temporary build directory contains the generated `.o` files, `core.a`, linker map and images.
Keep these out of version control. The map shows which members supplied the firmware.
For example, check for `core.a(stm32l4_iwdg.c.o)` with the watchdog enabled.
Use a clean build directory when changing compiler versions. The linker still uses the
compiler's standard C and math runtime. The host executables under `tools/` handle
packaging, debugging and uploads.

## Testing and maintenance

Use the [test strategy](tests/STRATEGY.md) to select checks and the [test cases](tests/CASES.md)
for procedures and expected results. The [runner guide](tests/README.md) explains how to
build and inspect images without uploading them. See the [maintenance review](MAINTENANCE.md) for
the verified fixes, release blockers and next investigations.

## Credits

Based on [Arduino Proffieboard](https://github.com/profezzorn/arduino-proffieboard)
and the [Arduino STM32L4 core](https://github.com/GrumpyOldPizza/arduino-STM32L4).
