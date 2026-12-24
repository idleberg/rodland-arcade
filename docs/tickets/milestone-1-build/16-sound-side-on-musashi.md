# 16: Sound side on Musashi

Status: done

**What to build:** Milestone 1's ticket 10, piece 1: the sound program runs on a second Musashi in the hybrid, and parity checks sound RAM. The design is ADR 0011 and ticket 10's resolution.

- The second Musashi context and `snd_mem`, the sound charge and clock at 7 MHz, and catch-up at each `$84308` write, `$80008` read, `$84300` write and line 240.
- ymfm's timer A and busy flag as deadlines on the sound clock, so ymfm comes in here (FetchContent, pinned, its notice in `THIRD-PARTY-NOTICES.txt`). OKI status reads return 0.
- `capture`'s additions to `trace.txt`: the sound PC at the dump, the latch reads, and the reset changes with their cycles. Every captured run is captured again.
- `parity`'s sound sync, the settled-sound compare of `snd.bin`, the sound parity mask, and the sound model and handshake miss reports.
- The sound C frontier, as main's: the last frame through which Musashi ran none of the sound program.
- The echo stub goes: outside parity, main reads the echo from the sound side.

**Blocked by:** 03 (Compressed reference).

- [x] Parity compares `snd.bin` on settled sound frames and passes on every captured run, with sound model misses and handshake misses each under 1 in 10,000.
- [x] `parity` prints each run's sound C frontier.
- [x] The hybrid has no echo stub.
- [x] `mise run test` passes.

## Comments

**2026-12-24, implementation:** the sound side is `src/soundcpu.c`, the YM2151 is `src/ym.cpp`, and the handshake and its sync are in `src/hybrid.c`.

| Run | Settled sound frames, all matching | Sound model misses | Handshake misses | Main model misses |
| --- | --- | --- | --- | --- |
| `attract` | 5,614 | 0 | 0 in 5,739 | 0 |
| `smoke` | 1,878 | 0 | 0 in 1,495 | 0 |
| `freeplay` | 7,252 | 0 | 0 in 7,146 | 0 (was 1) |
| `episode1` | 27,918 | 0 | 0 in 16,140 | 4 (was 1) |
| `episode2` | 31,744 | 0 | 0 in 23,204 | 2 |

- **`trace.txt`** has three more fields: the sound PC at the dump, the latch reads and the resets. The resets are in main-CPU cycles, not sound-CPU ones as ticket 10 has it, because rounding to a sound cycle loses a third (ADR 0011).
- **The sound C frontier is `none`** in every run until ticket 17: Musashi runs the sound program from power-on. There is no table of translated sound routines yet either.
- **Main's sync changed too.** The handshake showed the clock re-anchoring up to 70 cycles early in settled frames, so it now counts what's left of `wait_vblank`'s spin (`docs/research/cpu-timing.md`). `episode1`'s three new model misses are ticks that end 1 to 17 cycles after line 240.
- **Dev play** now waits out the sound program's RAM clear after each `sound_reset`, about 6 frames, as the original does. `tests/test_hybrid.c` checks it against MAME's frames.
- **For ticket 19:** writes to the OKIs are dropped in `soundcpu_write`, and nothing calls ymfm's `generate()`.
- **Not run here:** CI. The build now needs a C++14 compiler, which its three runners have.
