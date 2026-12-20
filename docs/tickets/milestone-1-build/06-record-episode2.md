# 06: Record episode2

Status: done

**What to build:** The `episode2` master run: one player through episode 2 to its ending, and on until attract is back. Select episode 2 on the start screen with Down three times (`episode_select`, ticket 09). Continue with a coin after a game over as often as it takes.

- Default DIP switches.
- One recording from power-on.
- Episode 2's page layout changes from round index 23 (ticket 07), so the run has to get past it on the way to the ending.
- `mise run record episode2`. Once ticket 03 is done, `mise run capture episode2`, then commit `tests/fixtures/episode2.log`.
- MAME stays at 0.289, the version in `attract.log`'s header, until milestone 1 is done: a `.inp` replays only on the MAME that recorded it. The `.inp` in `work/mame/inp/` is the run's only copy, so back it up.

**Blocked by:** 03 (Compressed reference), for the capture only.

- [x] `work/mame/inp/episode2.inp` is recorded and backed up.
- [x] `mise run capture episode2` passes its read tap, and `tests/fixtures/episode2.log` is committed.
- [x] The run reaches episode 2's ending and attract after it.

## Comments

**2026-12-20:** `work/mame/inp/episode2.inp` is recorded (dsw `BFFF`, MAME 0.289, 91504 frames) and `mise run capture episode2` passed with no `error.txt`: 91503 frames traced. The `.inp` and its `cfg/episode2/` are backed up, checksums verified. The trace's `wait_vblank` callers back the last box: the run never reaches the game over (`$7778`), and its last round ends like episode 1's (`$4E2C`, `$4EB6`, `$4FCC`, `$4730`, then `$78B8`, for 1146 frames against episode 1's 508), and from frame 91379 it ends as smoke does, through `attract_loop`. It also completes an EXTRA bonus (`extra_bonus_p1` waits in 1502 frames). Whether the ending was reached is from the player's report, and passing round index 23 follows from that; no unpacked RAM was checked.
