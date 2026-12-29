# DeferredSave

Use this opt-in helper for a replaceable setting such as a volume preference.
A rapid series of edits becomes one save of the latest value. Existing file
operations and ProffieOS behavior are unchanged until an application uses it.

The [SaveWhenIdle sketch](examples/SaveWhenIdle/SaveWhenIdle.ino) uses serial
commands and a RAM destination. It leaves the SD card untouched.

## Ownership and durability

- Give each destination one foreground owner and one `DeferredSave<State>`.
  Supply small, self-contained values. Pointers inside a struct still borrow
  storage. The helper keeps one value in RAM and copies it onto the stack
  for the duration of a commit. It allocates no heap memory.
- `queue(value)` returns true when it replaces a waiting update. A queued
  change is volatile. Power loss or reset before a successful commit loses
  it. Keep ordered changes, recordings, explicit saves and acknowledged
  transfers on their existing checked paths.
- Call `service(busy, locked, commit)` from the main loop, never from an ISR.
  Supply fresh activity and ownership checks. The callback runs synchronously
  and must return true only after completing the save. The flags do not
  provide synchronization. Serialize playback starts and storage handoff
  with the commit.
- Scope pending work to its original card, directory and preset. Before
  switching destinations, finish or explicitly resolve any pending save.
  A partial write can change the file. The helper provides no atomic file
  replacement or power-loss recovery.

| Result | Meaning |
| --- | --- |
| `Empty` | No pending value. |
| `Busy` | Playback, storage ownership or an active commit prevented a call. |
| `Saved` | The callback acknowledged this snapshot. Check `pending()` for newer work. |
| `Failed` | The latest value remains pending. Report the error and retry only when appropriate. |

An update queued from inside the callback survives either outcome. A nested
service call returns `Busy`. Concurrent calls from another task are unsupported.

## Using an existing SD writer

Prepare any destination file under exclusive ownership before playback.
For each commit, acquire storage ownership and recheck activity and the
destination. Release ownership on every exit. Check the write count, flush,
close and inspect `getWriteError()` on the same Arduino File. Preserve the
application's file format, validation and recovery policy. Do not retry
a failed metadata update blindly.

ProffieOS 8.10 already [defers some automatic saves](https://github.com/profezzorn/ProffieOS/blob/3c991a7ff224b3e486402efcb9f724b517921488/props/prop_base.h#L326-L357)
while [the amplifier is active](https://github.com/profezzorn/ProffieOS/blob/3c991a7ff224b3e486402efcb9f724b517921488/sound/amplifier.h#L20-L35).
For an additional optional setting, check `AmplifierIsActive()` for audio.
Check `AudioStreamWork::SDActive()` for other stream users and
`AudioStreamWork::sd_is_locked()` for a pre-existing SD lock. Also account
for host ownership and any application-specific activity. A quiet audio
sample or a stopped blade is insufficient. Inside the callback, use the
application's normal SD lock around the complete transaction. Recheck
activity after locking and schedule any required refill after unlocking.
A void save routine cannot by itself confirm successful storage.
