# 04: Record smoke

Status: done

**What to build:** The `smoke` master run, the first played one. Insert a coin, press 1P START, play round 1 and into round 2, then lose every life. Let the game over and any continue offer run out without a coin, and stop once attract is back. It also finishes bootstrap 04.

- Default DIP switches.
- `mise run record smoke`. Once ticket 03 is done, `mise run capture smoke`, then commit `tests/fixtures/smoke.log`.
- MAME stays at 0.289, the version in `attract.log`'s header, until milestone 1 is done: a `.inp` replays only on the MAME that recorded it. The `.inp` in `work/mame/inp/` is the run's only copy, so back it up.

**Blocked by:** 03 (Compressed reference), for the capture only.

- [x] `work/mame/inp/smoke.inp` is recorded and backed up.
- [x] `mise run capture smoke` passes its read tap, and `tests/fixtures/smoke.log` is committed.
- [x] Bootstrap 04's first box is ticked, and that ticket is done.

## Comments

**2026-12-20:** `work/mame/inp/smoke.inp` is recorded (dsw `BFFF`, MAME 0.289) and `mise run capture smoke` passed with no `error.txt`. The `.inp` and its `cfg/smoke/` are backed up, checksums verified.
