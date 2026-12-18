# 07: Record freeplay

Status: ready-for-human

**What to build:** The `freeplay` master run, which covers three needs with one `DSW` word: free play (ticket 09), a flipped screen (ticket 07's flipped screenshot), and player 2's code (`player2_init`, `extra_bonus_p2`), which no other run reaches.

- DIP switches: Coin A on free play, flip screen on, the rest at their defaults.
- The DIP switches must hold from power-on. Run `mise run record freeplay` once, set them in MAME's DIP switch menu and quit, which saves them in `work/mame/cfg/freeplay/`. Delete that first `work/mame/inp/freeplay.inp`, then record for real, checking the menu shows the switches before playing.
- Play: a 2P start, a few rounds with both players, and a game over for both. Then a 1P start, with player 2 joining mid-game on 2P START, played on to a game over and back to attract. An EXTRA bonus for player 2 is welcome but not required.
- `mise run record freeplay`. Once ticket 03 is done, `mise run capture freeplay`, then commit `tests/fixtures/freeplay.log`.
- MAME stays at 0.289, the version in `attract.log`'s header, until milestone 1 is done: a `.inp` replays only on the MAME that recorded it. The `.inp` in `work/mame/inp/` is the run's only copy, so back it up.

**Blocked by:** 03 (Compressed reference), for the capture only.

- [ ] `work/mame/inp/freeplay.inp` is recorded and backed up.
- [ ] `mise run capture freeplay` passes its read tap, and `tests/fixtures/freeplay.log` is committed.
- [ ] The run has a 2P start, player 2 joining mid-game, and the screen flipped from power-on.
