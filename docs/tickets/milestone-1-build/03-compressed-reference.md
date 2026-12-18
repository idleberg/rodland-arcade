# 03: Compressed reference

Status: needs-triage

**What to build:** A run played through to an ending gets a reference that fits on disk. Raw, a frame costs 0x1E800 bytes of `ram.bin` and 64 KB of `snd.bin`: about 640 MB a minute of play, and an episode played to its ending takes about an hour. Consecutive frames differ little; bootstrap 04 measured 45–66 bytes of work RAM a frame during play.

- `ram.bin` and `snd.bin` hold each frame XORed with the frame before it, deflated with miniz. miniz comes through FetchContent, pinned; it's the library ticket 11 chose for reading zips. Each file stays one stream with every frame, read in order from frame 1, as `parity` already reads it (ADR 0007).
- `capture` packs as MAME runs, so the raw stream never lands on disk whole.
- `capture <run>` with no last frame runs to the end of the recording.
- `capture` refuses to run when MAME's version isn't the one in the header of the run's committed input log. A `.inp` replays only on the MAME that recorded it, and MAME stays at 0.289 for milestone 1.
- ADR 0007's note that "a long run is a few GB" is amended, and the layout comment in `tools/capture.lua` updated.
- `attract`'s reference is captured again in the new form.

**Blocked by:** None.

- [ ] `mise run capture attract` writes the packed reference, and `parity` passes on it as before.
- [ ] No raw `ram.bin` or `snd.bin` is written whole during a capture.
- [ ] `attract`'s packed size is measured and noted in ADR 0007.
- [ ] `capture` refuses a MAME version other than the log header's.
- [ ] `mise run test` passes.
