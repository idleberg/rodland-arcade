# 05: Record episode1

Status: ready-for-human

**What to build:** The `episode1` master run: one player through episode 1 to its ending, and on until attract is back. Continuing with a coin after a game over is plain play (milestone 1's ticket 12), so continue as often as it takes. Complete at least one EXTRA bonus: the display model needs its sprite trails.

- Default DIP switches.
- One recording from power-on.
- `mise run record episode1`. Once ticket 03 is done, `mise run capture episode1`, then commit `tests/fixtures/episode1.log`.
- MAME stays at 0.289, the version in `attract.log`'s header, until milestone 1 is done: a `.inp` replays only on the MAME that recorded it. The `.inp` in `work/mame/inp/` is the run's only copy, so back it up.

**Blocked by:** 03 (Compressed reference), for the capture only.

- [ ] `work/mame/inp/episode1.inp` is recorded and backed up.
- [ ] `mise run capture episode1` passes its read tap, and `tests/fixtures/episode1.log` is committed.
- [ ] The run reaches episode 1's ending and attract after it.
- [ ] At least one EXTRA bonus is completed.
