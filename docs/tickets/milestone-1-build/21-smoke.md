# 21: Smoke

Status: done

**What to build:** `smoke` runs in C to its last frame: from a coin through `game_session` (`$3D06`), the start screen (`$3F54`, `episode_select`), the story (`$40DC`, `$41B0`), `round_loop` (`$4382`) for round 1 and into round 2, and the game over (`$756A`, `$7778`, `$78B8`) back to attract (`docs/research/frame-scheduling.md`).

- From ticket 09: lives in `player1_init` and `player2_init`, with the SW2 1–2 carry and Infinite, and the default episode.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 04 (Record smoke), 32 (Attract demo, the enemies).

- [x] `smoke`'s C frontier is at or past its last frame.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-26, triage:** no split. `smoke` ran about 1,130 instructions on the original past frame 199, as many as ticket 32 translated.

**2026-12-26, implementation:** the game's scenes are in the new `src/session.c`, with a test group of their own, `diff_session`.

- **`smoke` runs in C to its last frame**, 4434. The other runs stay in C to 4541 (`freeplay`), 4990 (`episode1`) and 5270 (`episode2`).
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **`game_session` runs scene by scene.** It returns 0 at the game's end, or the address the original goes on from. The hybrid traps `$3D06`, `$4166`, `$44D2` and `$7514`, so C takes over again where the original leads back to one of them.
- **Beyond what `smoke` reaches**, because it's in the same routine: the last flower picked (`$5398`) and the rest of the round's end (`$44D2`), both episodes' starts, and going on with a credit (`$7514`).
- **Still on the original:**
  - the story between the rounds and the ending (`$4506`), and the end of the game after it (`$778C`)
  - the special rounds (`$47E0`, `$4E2C`)
  - the EXTRA bonuses (`$5818`, `$6694`)
  - the name entry after its first step, and the bookkeeping services the port doesn't call
- **There are 31 rounds.** Past that, `ROUND` only counts the scenes after the last one, and the special rounds' end goes straight to `$4506` with it. `round_over` leaves those cases out, so whoever translates `$4506` has to bring them.
- **The original's quirks, kept:**
  - After 99, the round's seconds go on from 10.
  - `$406C` clears player 1's high score round twice, and never player 2's.
- **Fixed on the way:** a player joining a round read the credits before `player_init` and wrote them after it, so a coin counted in between was lost. The original reads them after.
- **`$550A` has no name in `re/symbols.txt`.** A symbol there would cut `$5502` off from the branch that makes it a block, and parity's sync goes by those.
- **Coverage** was measured on the tests: they run every line of `src/session.c`.
- The new names went straight into `re/symbols.txt`. `mise run import` brings them into Ghidra. It drops any name not yet exported.
- Not run here: CI on Linux and Windows.
