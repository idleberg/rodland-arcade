# 06: Record episode2

Status: ready-for-human

**What to build:** The `episode2` master run: one player through episode 2 to its ending, and on until attract is back. Select episode 2 on the start screen with Down three times (`episode_select`, ticket 09). Continue with a coin after a game over as often as it takes.

- Default DIP switches.
- One recording from power-on.
- Episode 2's page layout changes from round index 23 (ticket 07), so the run has to get past it on the way to the ending.
- `mise run record episode2`. Once ticket 03 is done, `mise run capture episode2`, then commit `tests/fixtures/episode2.log`.
- MAME stays at 0.289, the version in `attract.log`'s header, until milestone 1 is done: a `.inp` replays only on the MAME that recorded it. The `.inp` in `work/mame/inp/` is the run's only copy, so back it up.

**Blocked by:** 03 (Compressed reference), for the capture only.

- [ ] `work/mame/inp/episode2.inp` is recorded and backed up.
- [ ] `mise run capture episode2` passes its read tap, and `tests/fixtures/episode2.log` is committed.
- [ ] The run reaches episode 2's ending and attract after it.
