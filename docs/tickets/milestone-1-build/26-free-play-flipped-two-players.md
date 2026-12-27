# 26: Free play, two players

Status: done

**What to build:** `freeplay` runs in C to its last frame: player 2's code (`player2_init`, `extra_bonus_p2` `$6694`, its trails) and free play wherever the program tests it.

- From ticket 09: the free-play test is live, so a mid-run change to Coin A gets a differential test.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 07 (Record freeplay), 21 (Smoke).

- [x] `freeplay`'s C frontier is at or past its last frame.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-27, implementation:** not split. All that `freeplay` still ran on the original was the entry of a name in the high scores (`$1F9D6` to `$20800`), 365 instructions, first reached in frame 8895. It's in `src/round.c`, after the step that finds each score its place.

- **`freeplay` runs in C to its last frame**, 15830, from 8894.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **Player 2's code was in C already:** `player2_init`, and `extra_bonus_p2` with its trails (ticket 35). No master run reaches the bonus, so `diff_session` covers it.
- **Free play** is tested in four places, all in C, each with a differential test for coin A on it and off it: `coinage_read`, `attract_loop`, the demo and `draw_credits`. For a change in the middle of a run, `diff_boot` has `coinage_read` with the coinage latched and every setting of the switch, and now `credits_update` with free play latched and coin A off it. The original then goes on giving 99 credits a tick for no coins, and so does the C.
- **Left out as dead**, as in ticket 10: the branches for `$F0D7A` at 0, another version's texts and letters. So is the hand's step past a space (`$20698`, `$206DC`, `$20720`, `$20760`), as only that version's letters have any.
- **Tests:** `diff_session` runs `hiscore_check` over 3,000 layouts of the three steps, two ticks each. A throwaway build showed that they run every new line, take both sides of every new branch, and that every block address charged is one the original runs, in the same order and at the same cycle.
- `call_original_saved` is gone, as nothing calls it any more.
- **Ticket 40** had the name entry on its list too, and doesn't now.
- The new names went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.
