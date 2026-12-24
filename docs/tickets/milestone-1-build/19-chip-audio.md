# 19: Chip audio

Status: done

**What to build:** Milestone 1's ticket 10, piece 2: the chips make sound. Before each YM2151 or OKI write, that chip is rendered up to the write's sound cycle into the frame's buffers, at its native rate: 54,687.5 Hz stereo for the YM2151 through ymfm, and 30,303 Hz mono for each OKI through our own small model (ticket 02). The shell takes the buffers at line 240. Parity renders no audio. Code ported from MAME gets its BSD-3 header (`AGENTS.md`).

**Blocked by:** 16 (Sound side on Musashi).

- [x] Each chip renders into the frame's buffers up to each write, at its native rate.
- [x] Parity renders nothing and runs no slower.
- [x] `mise run test` passes.

## Comments

**2026-12-24, implementation:** `src/chips.c` has the frame's buffers, `src/oki.c` is the OKI, ported from MAME, and `src/ym.cpp` now renders too. The hybrid sends every chip write through `chips.h`.

- **Checked against MAME:** the whole of `smoke` was rendered and compared with MAME 0.289's `-wavwrite` of the same recording. The offset stays constant, and fitting each chip on its own gives gains of 0.80 for the YM2151 and 0.30 for OKI #1, the board's routes in `megasys1.cpp`. About 1% is left over, from the resampling. The scripts were throwaway. OKI #2 isn't in `smoke`: it plays in `episode1`, from frame 4,789, which wasn't compared.
- **Parity** renders nothing. `smoke` takes 2.7 s with and without this ticket, and every captured run passes with the same misses as before.
- **For ticket 20:** at line 240 the frame's audio is in `ChipsAudio` until the game goes on. Samples are floats, 973 or 974 stereo pairs for the YM2151 and 539 or 540 for each OKI. Four OKI voices together can go past 1, so apply the 0.30 before anything clips.
- **`attract` never uses an OKI.** The first sound from one in `smoke` is START's, at frame 325.
- Not run here: CI on Linux and Windows.
