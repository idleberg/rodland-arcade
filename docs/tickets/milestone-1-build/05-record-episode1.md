# 05: Record episode1

Status: done

**What to build:** The `episode1` master run: one player through episode 1 to its ending, and on until attract is back. Continuing with a coin after a game over is plain play (milestone 1's ticket 12), so continue as often as it takes. Complete at least one EXTRA bonus: the display model needs its sprite trails.

- Default DIP switches.
- One recording from power-on.
- `mise run record episode1`. Once ticket 03 is done, `mise run capture episode1`, then commit `tests/fixtures/episode1.log`.
- MAME stays at 0.289, the version in `attract.log`'s header, until milestone 1 is done: a `.inp` replays only on the MAME that recorded it. The `.inp` in `work/mame/inp/` is the run's only copy, so back it up.

**Blocked by:** 03 (Compressed reference), for the capture only.

- [x] `work/mame/inp/episode1.inp` is recorded and backed up.
- [x] `mise run capture episode1` passes its read tap, and `tests/fixtures/episode1.log` is committed.
- [x] The run reaches episode 1's ending and attract after it.
- [x] At least one EXTRA bonus is completed.

## Comments

**2026-12-20:** `work/mame/inp/episode1.inp` is recorded (dsw `BFFF`, MAME 0.289, 77553 frames) and `mise run capture episode1` passed with no `error.txt`: 77552 frames traced. The `.inp` and its `cfg/episode1/` are backed up, checksums verified. The trace's `wait_vblank` callers back the last two boxes: `extra_bonus_p1` waits in 1502 frames, and from frame 77005 the run ends as smoke does, through `attract_loop`. Whether the ending was reached is from the player's report; no unpacked RAM was checked.
