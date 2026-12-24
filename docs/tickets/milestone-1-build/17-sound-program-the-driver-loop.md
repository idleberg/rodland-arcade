# 17: Sound program, the driver loop

Status: done

**What to build:** Milestone 1's ticket 10, piece 3, first half: the sound program runs in C from its reset vector through its RAM clear, the timer-A poll (`$4AA`–`$4B4`), the latch read, the echo and the command dispatch. Charges come from `tools/charges.c` over `sound.bin`, names from `re/symbols-sound.txt`, and the findings are in `docs/research/sound-program.md`. The sound program has 54 routines; the track engine is ticket 18's.

The run is `attract` and N is 1420, set at triage: the first command that isn't 0 (`$001A`) is read in frame 1421, and starting it calls `release_track`, which is ticket 18's. The dispatch itself is translated here, starts and stops included.

**Blocked by:** 16 (Sound side on Musashi).

- [x] The run's sound C frontier is at or past N.
- [x] `mise run parity` passes on every captured run, with each kind of miss under 1 in 10,000.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-24, implementation:** the C is `src/soundprog.c`, its host is in `src/soundcpu.c`, and the differential tests are `tests/test_sound.c`.

| Run | Sound C frontier | First command that isn't 0 | Sound model misses | Handshake misses |
| --- | --- | --- | --- | --- |
| `attract` | 1,420 | frame 1,421 | 0 | 0 in 5,739 |
| `smoke` | 199 | frame 200 | 0 | 0 in 1,495 |
| `freeplay` | 500 | frame 501 | 0 | 0 in 7,146 |
| `episode1` | 544 | frame 545 | 0 | 0 in 16,140 |
| `episode2` | 116 | frame 117 | 0 | 0 in 23,204 |

Main's model misses are ticket 16's: 4 in `episode1`, 2 in `episode2`, 0 in the others.

- **Translated:** `reset`, `sound_init`, `ram_clear`, `main_loop`, `command_read`, `release_fm_tracks`, `release_fm6_fm7`, `cmd_fade_out`, the three `start_code`s, `track_init`, `track_init_b`, `timer_tick`, `ym_write`, `ym_write_raw` and `ym_wait_busy`. In C they have `snd_` before the name where another file calls them.
- **Left on Musashi, for ticket 18:** the calls to `release_track`, `fm_set_volume` and the six `tick_group`s, and all they reach. They call `ym_write` in C.
- **The sound program has its own thread** in the hybrid, because C has to stop in the middle of a routine once it's caught up with main (ADR 0011). `parity` runs no slower.
- **Blocks are split in two places,** so that line 240 and main's echo reads fall where they do on Musashi: before the echo's write in `command_read`, and before the `beq` of the timer poll.
- **The differential tests** compare RAM, cycles and every register access with its cycle, and check that the original runs each block the C charges. One test sends 40 commands in a row on the same RAM: every group started, repeated, changed and stopped, the fade, and high bytes above 5, most of which no run sends.
- **Not run here:** CI.
