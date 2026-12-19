# 03: Compressed reference

Status: done

**What to build:** A run played through to an ending gets a reference that fits on disk. Raw, a frame costs 0x1E800 bytes of `ram.bin` and 64 KB of `snd.bin`: about 640 MB a minute of play, and an episode played to its ending takes about an hour. Consecutive frames differ little; bootstrap 04 measured 45–66 bytes of work RAM a frame during play.

- `ram.bin` and `snd.bin` hold each frame XORed with the frame before it, deflated with miniz. miniz comes through FetchContent, pinned; it's the library ticket 11 chose for reading zips. Each file stays one stream with every frame, read in order from frame 1, as `parity` already reads it (ADR 0007).
- `capture` packs as MAME runs, so the raw stream never lands on disk whole.
- `capture <run>` with no last frame runs to the end of the recording.
- `capture` refuses to run when MAME's version isn't the one in the header of the run's committed input log. A `.inp` replays only on the MAME that recorded it, and MAME stays at 0.289 for milestone 1.
- ADR 0007's note that "a long run is a few GB" is amended, and the layout comment in `tools/capture.lua` updated.
- `attract`'s reference is captured again in the new form.

**Blocked by:** None.

- [x] `mise run capture attract` writes the packed reference, and `parity` passes on it as before.
- [x] No raw `ram.bin` or `snd.bin` is written whole during a capture.
- [x] `attract`'s packed size is measured and noted in ADR 0007.
- [x] `capture` refuses a MAME version other than the log header's.
- [x] `mise run test` passes.

## Comments

**2026-12-19, implementation:** `tools/ref.{h,c}` packs and reads the stream, with miniz 3.1.2 through FetchContent. `tools/pack.c` wraps the packer: `pack <frame size> <out>` takes frames on stdin. `capture.lua` opens one `pack` per file with `io.popen`, so MAME's dumps go down a pipe. `parity` reads through `ref_next`.

- `attract`, captured again to frame 8000: `ram.bin` is 1,736,379 bytes and `snd.bin` 659,390, from 999,424,000 and 524,288,000 raw. Both unpack byte for byte to the raw reference from before, and `trace.txt` and the log are unchanged. Parity passes as before, in 3.1 s.
- Box 1 ran as `mise run capture attract 8000`. `attract` has no recording, so it has no end to run to. With no recording and no last frame, `capture` stops and asks for one.
- The version check is in the task, before it deletes the old reference. It compares the first word of `mame -version` with the log's `mame` line, so it says nothing when a run has no committed log yet.
- With no last frame, `capture` runs until MAME's `-exit_after_playback`. A stop notifier then closes the pipes. The last frame's dump is in `ram.bin`, `snd.bin` and the log, but not in `trace.txt`, because its events never finished. `parity` already takes the shorter of the two. Checked on a throwaway 5-second recording: 282 frames packed, 281 traced, parity passes.
- `capture` now depends on `build`, for `pack`. It prints the frame count and both file sizes.
- miniz has no notice in `THIRD-PARTY-NOTICES.txt` yet. Only tools link it, and nothing that ships does. Ticket 14 adds the notice when the loader takes it on.
- Tests: `ref` round-trips frames, checks the bytes are plain zlib of the XOR deltas, refuses a cut stream and a partial last frame, and runs `pack` through a pipe for its exit codes.
- Not run here: typos and hk (mise couldn't install them offline), and CI on Linux and Windows. The Windows path of `test_ref`'s `_popen` hasn't run anywhere. clang-format 23.1.7 from Homebrew passes on the new and changed C files.
