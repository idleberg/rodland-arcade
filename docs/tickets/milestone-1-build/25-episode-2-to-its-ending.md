# 25: Episode 2, up to the second special round

Status: done

**What to build:** `episode2` runs in C through its first special round, `$10`. `episode2` runs about 1,060 instructions of this that aren't in C yet:

- **Rounds 3 to 10:** two more kinds of enemy shot, `$11` (`$15D4E`) and `$15` (`$15BA0`), from the table at `$14B66`.
- **Special round `$10`:** its step (`$18126`, from the table at `$4B9EE`) and what it calls, up to `$18FF2`, and its branch at `$1AC5E`.

N is 31865, the last frame before the second special round's code runs. Tickets 41 to 44 have the rest.

**Episode 2 stays off in the release build** (decided 2026-12-27). It goes behind the condition that hides its password in the ending's last picture: `HasEpisode2`, `true` in the dev build (`src/hybrid.c`) and `false` in the release build (`src/release.c`).

- The new code needs no condition of its own. `DSW` is fixed, so the start screen's code is the only way in, and `episode_select` already checks `HasEpisode2`.
- Turning it on for players is a decision for later, and not part of tickets 25 or 41 to 44.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 06 (Record episode2), 40 (Episode 1, the ending). Both are done.

- [x] `episode2`'s C frontier is at or past 31865.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run coverage` passes, and what's in C now is no longer marked `left out:` in the source or in `re/dead.txt`.
- [x] `mise run test` passes, with `HasEpisode2` still `false` in the release build.

## Comments

**2026-12-20:** Deferred: whether to port episode 2 at all is undecided. The `episode2` recording (ticket 06) stays, so the decision costs nothing either way.

**2026-12-27:** Left out of milestone 1, so it no longer blocks ticket 27. Whether to port it later is still open. `mise run coverage` lists where the C still goes to the original for it.

**2026-12-27, decided:** it's being ported, and stays switched off in the release build. It doesn't hold up ticket 28.

**2026-12-27, triage:** split. `episode2` runs in C to frame 5705 today. After that it still runs 7,826 instructions on the original. 487 of those are in C already, and run there only because code on the original calls them. This is the rest, by where it first runs:

| Frames | What | To translate | Never run by `episode2` | Ticket |
|---|---|---|---|---|
| 5706–21594 | rounds 3 to 10 | 255 | 11 | 25 |
| 21595–31865 | special round `$10`, rounds 11 to 15 | 805 | 123 | 25 |
| 31866–37724 | special round `$11` | 877 | 78 | 41 |
| 37725–51989 | rounds 16 to 27 | 362 | 27 | 41 |
| 51990–60886 | special round `$12`, round 28 | 973 | 70 | 42 |
| 60887–64998 | rounds 29 to 31 | 216 | 23 | 42 |
| 64999–77911 | special round `$13` | 3,015 | 99 | 43 |
| 77912–81380 | the story after it | 33 | 6 | 44 |
| 81381–87761 | special round `$14` | 654 | 3 | 44 |
| 87762–91503 | the ending, the staff roll, and attract | 149 | 2 | 44 |

- **How it was counted:** a throwaway build of `parity` logged the first frame of each instruction that Musashi ran.
- **Never run by `episode2`** is what the branches and calls in that code can also lead to, but the recording doesn't reach. It needs differential tests, or a reason in `re/dead.txt`. The count doesn't follow jump tables, and which slice an instruction belongs to is a guess by its address.
- **Already in C:** the page layouts, among them the one from round index 23, and the switch to episode 2 (`$F3044`), which this ticket used to name.

**2026-12-28, implementation:** the first special round is a tank and waves of bugs. The tank comes in, goes from place to place and fires shells. The bugs drop in five at a time, bounce, and walk off the side. Hit by a rod, a bug lies there for a while. Once the tank is beaten, it blows up and the round is over. It's in `src/bosses2.c`, which is new. The two kinds of shot are in `src/enemies.c`, with the others: `$15` goes straight up, and `$11` is a row of three sprites that goes ahead.

- **`episode2` runs in C to frame 31865**, from 5705: to 21594 with the shots, and the rest with the round.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **A slip of the original's**, kept: when the tank is gone, the loop at `$186A4` that clears the blasts' sprites adds the long at address `$10`, an exception vector, where it means the number `$10`. So it clears the first of the seven, and writes to six places that aren't theirs.
- **Left out of the C, as they can't be reached:** the bugs that leave something behind, since nothing sets the word that says so, and the end of a bounce past `$80`. They're in `re/dead.txt` with their reasons, as are a few more blocks of the shots and the score.
- **Still on the original:** what's marked `left out:` for episode 2 now names the ticket that has it, 41, 43 or 44. In `boss_limit` that's round `$14`'s test.
- **Tests:** `diff_tank` runs the round from any state, over three ticks in each of 4,000 layouts. `diff_enemies` covers the two shots, thrown and in flight. They cover what `episode2` doesn't reach. A throwaway build showed that the tests run every new line and both ways of every branch in `src/bosses2.c`, and that every block address charged in the new code is one the original runs, in the same order and at the same cycle.
- **Names:** the new ones went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.
