# 08: Record testmode

Status: wontfix

**What to build:** The `testmode` master run: power on with the service switch on and go through test mode (`docs/research/dip-switches-and-test-mode.md`, section 2).

- DIP switches: the service switch (SW1 8) on, the rest at their defaults.
- The DIP switches must hold from power-on. Run `mise run record testmode` once, set them in MAME's DIP switch menu and quit, which saves them in `work/mame/cfg/testmode/`. Delete that first `work/mame/inp/testmode.inp`, then record for real, checking the menu shows the switches before playing.
- Play: let the RAM test finish. Hold 1P START a moment to step through the screens: crosshatch, colour bars, sound test, input test. On the sound test, step the code with P1 Up and Down and send several with BUTTON1, songs and effects both. On the input test, press every input of both players, both coins and the service coin. Then 1P START with BUTTON1 returns to the crosshatch; step through once more. Only a reset leaves test mode, so stop by quitting MAME.
- `mise run record testmode`. Once ticket 03 is done, `mise run capture testmode`, then commit `tests/fixtures/testmode.log`.
- MAME stays at 0.289, the version in `attract.log`'s header, until milestone 1 is done: a `.inp` replays only on the MAME that recorded it. The `.inp` in `work/mame/inp/` is the run's only copy, so back it up.

**Blocked by:** 03 (Compressed reference), for the capture only.

- [ ] `work/mame/inp/testmode.inp` is recorded and backed up.
- [ ] `mise run capture testmode` passes its read tap, and `tests/fixtures/testmode.log` is committed.
- [ ] The run shows all four screens twice, several sound codes, and every input.

## Comments

**2026-12-22:** Deferred: the port has no DIP switch features for now, so test mode can't be reached in it. Service mode is meant to come back with the launch menu, an upcoming feature (milestone 1's map).

**2026-12-23:** Won't be recorded: the run isn't needed. If test mode is ported (ticket 09), differential tests cover it.
