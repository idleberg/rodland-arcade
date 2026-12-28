# 42: Episode 2, up to the fourth special round

Status: done

**What to build:** `episode2` runs in C through its third special round, `$12`, and rounds 28 to 31. `episode2` runs about 1,190 instructions of this that aren't in C yet:

- **Special round `$12`:** its step (`$19796`, from the table at `$4B9EE`) and what it calls, up to `$1A268` and from `$1A3B6` to `$1A9E6`.
- **Rounds 28 to 31:** the last kind of enemy shot, `$16` (`$16220`), up to `$165D0`.

N is 64998, the last frame before the fourth special round's code runs.

Episode 2 stays off in the release build, behind `HasEpisode2`. Ticket 25 has the details, and the table that this slice comes from.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 41 (Episode 2, up to the third special round).

- [x] `episode2`'s C frontier is at or past 64998.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run coverage` passes, and what's in C now is no longer marked `left out:` in the source or in `re/dead.txt`.
- [x] `mise run test` passes, with `HasEpisode2` still `false` in the release build.

## Comments

**2026-12-28, implementation:** the third special round has two robots, one the other's mirror, which share the blows they've had. They come in, circle opposite ways, and throw a globe at a player they're in line with and at least `$40` away from. Once they're level, each on its own side, they join in the middle, draw apart, fire eight globes at once, close again and go back. After a blow, the next one counts only `$3C` ticks later. Once they've had enough, or when the time is up, they blow up in stages and throw off globes that do no harm. It's in `src/bosses2.c`, after the second one. Kind `$16`'s shot is in `src/enemies.c`: four sprites that go out from the enemy, up, down and to the sides, or by the corners.

- **`episode2` runs in C to frame 64998**, from 51989.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **Past the range given:** kind `$16`'s second throw, `$165D2`, goes on to `$1671C`, and is in C to its end. With it, all of the enemies' code is, so `call_original_enemy` is gone.
- **Shared, not copied:** the throws of all the kinds now look for a free shot in one place (`shot_slot`), and the tank's blasts and the robots' are cleared in one (`blasts_clear`).
- **Two slips of the original's**, kept. When a globe is gone, the loop that should clear all of its slot clears the first word 17 times. When the blasts are over, only the first of their sprites is cleared, as in the tank's round.
- **Left out of the C, as it can't be reached:** what the original has for only one of the robots being there. They come and go in the same tick. The blocks that can't run are in `re/dead.txt` with their reasons.
- **Tests:** `diff_robots` runs the round from any state, over three ticks in each of 4,000 layouts, and `diff_enemies` has the shot and both throws. A throwaway build showed that they run every new line and both ways of every new branch.
- **`mise run coverage` found a gap that line coverage hid:** both throws are the same C, and `diff_enemies` never got to a throw by the corners. It now aims half of that kind's enemies at one.
- **Names:** the new ones went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.
