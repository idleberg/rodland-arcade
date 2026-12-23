# 07: Record freeplay

Status: done

**What to build:** The `freeplay` master run, which covers two needs: free play (ticket 09) and player 2's code (`player2_init`, `extra_bonus_p2`), which no other run reaches.

- DIP switches: Coin A on free play, the rest at their defaults. Flip screen stays off: the port doesn't support it (ticket 12).
- The DIP switches must hold from power-on. Run `mise run record freeplay` once, set them in MAME's DIP switch menu and quit, which saves them in `work/mame/cfg/freeplay/`. Delete that first `work/mame/inp/freeplay.inp`, then record for real, checking the menu shows the switches before playing.
- Play: a 2P start, a few rounds with both players, and both out of lives. Press 2P START during the countdown, so player 2 continues (`$7608`, which no other run reaches), play on briefly, and let the next countdown run out to the game over. Then a 1P start, with player 2 joining mid-game on 2P START, played on to a game over and back to attract. An EXTRA bonus for player 2 is welcome but not required.
- `mise run record freeplay`. Once ticket 03 is done, `mise run capture freeplay`, then commit `tests/fixtures/freeplay.log`.
- MAME stays at 0.289, the version in `attract.log`'s header, until milestone 1 is done: a `.inp` replays only on the MAME that recorded it. The `.inp` in `work/mame/inp/` is the run's only copy, so back it up.

**Blocked by:** 03 (Compressed reference), for the capture only.

- [x] `work/mame/inp/freeplay.inp` is recorded and backed up.
- [x] `mise run capture freeplay` passes its read tap, and `tests/fixtures/freeplay.log` is committed.
- [x] The run has a 2P start, player 2 continuing from the countdown, player 2 joining mid-game, and free play on from power-on.

## Comments

**2026-12-23:** `work/mame/inp/freeplay.inp` is recorded (dsw `B8FF`, MAME 0.289, 15831 frames) and `mise run capture freeplay` passed with no `error.txt`: 15830 frames traced. The `.inp` and its `cfg/freeplay/` are backed up, checksums verified. The last box was checked in the captured RAM and input log: a 2P start at frame 539, with player 1 joining at 1513; player 2 continues from the countdown at 7005, and the next countdown runs out at 8708. A 1P start follows at 9596, with player 2 joining mid-game at 11042, a game over from 13959, and `attract_loop` from 14145 to the end. `CREDITS` is held at 99 from frame 66. One round is cleared with both players alive. No EXTRA bonus is completed, so `extra_bonus_p2` is still not reached by any run.
