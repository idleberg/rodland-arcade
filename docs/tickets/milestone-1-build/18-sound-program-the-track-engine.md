# 18: Sound program, the track engine

Status: done

**What to build:** Milestone 1's ticket 10, piece 3, second half: the rest of the sound program in C, the six groups of 16 tracks and everything they reach (`docs/research/sound-program.md`). After this, the sound program runs entirely in C in every run. Codes no run plays need differential tests.

**Blocked by:** 17 (Sound program, the driver loop).

- [x] Every run's sound C frontier is at its last frame.
- [x] `mise run parity` passes on every captured run, with each kind of miss under 1 in 10,000.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-24, implementation:** the track engine is `src/soundtrack.c`, the groups' ticks are in `src/soundprog.c`, and the differential tests are in `tests/test_sound.c`.

| Run | Sound C frontier | Sound model misses | Handshake misses |
| --- | --- | --- | --- |
| `attract` | 8,000, the last | 0 | 0 in 5,739 |
| `smoke` | 4,434, the last | 0 | 0 in 1,495 |
| `freeplay` | 15,830, the last | 0 | 0 in 7,146 |
| `episode1` | 77,552, the last | 0 | 0 in 16,140 |
| `episode2` | 91,503, the last | 0 | 0 in 23,204 |

Main's model misses are still ticket 16's: 4 in `episode1`, 2 in `episode2`, 0 in the others.

- **No Musashi in the sound program,** except in `parity --untrapped`, which still passes on `smoke`. The calls from C back into the original are gone from `src/soundcpu.c`.
- **The differential tests** cover every line and branch of `src/soundtrack.c`: tracks in random states, every opcode on every kind of track, `release_track` and `fm_set_volume`, and each of the 67 codes after 0 in each group, for 1,024 timer-A ticks, or 10,240 as music. Once, by hand, each code also ran as music for up to 102,400 timer-A ticks, and matched.
- **Left out:** the blocks the original never reaches. They're listed in `docs/research/sound-program.md`, section 7, with what the translation found, such as the fade that doesn't end its tracks.
- **Not run here:** CI.
