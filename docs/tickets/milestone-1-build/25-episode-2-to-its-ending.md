# 25: Episode 2, up to the second special round

Status: ready-for-agent

**What to build:** `episode2` runs in C through its first special round, `$10`. `episode2` runs about 1,060 instructions of this that aren't in C yet:

- **Rounds 3 to 10:** two more kinds of enemy shot, `$11` (`$15D4E`) and `$15` (`$15BA0`), from the table at `$14B66`.
- **Special round `$10`:** its step (`$18126`, from the table at `$4B9EE`) and what it calls, up to `$18FF2`, and its branch at `$1AC5E`.

N is 31865, the last frame before the second special round's code runs. Tickets 41 to 44 have the rest.

**Episode 2 stays off in the release build** (decided 2026-12-27). It goes behind the condition that hides its password in the ending's last picture: `HasEpisode2`, `true` in the dev build (`src/hybrid.c`) and `false` in the release build (`src/release.c`).

- The new code needs no condition of its own. `DSW` is fixed, so the start screen's code is the only way in, and `episode_select` already checks `HasEpisode2`.
- Turning it on for players is a decision for later, and not part of tickets 25 or 41 to 44.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 06 (Record episode2), 40 (Episode 1, the ending). Both are done.

- [ ] `episode2`'s C frontier is at or past 31865.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run coverage` passes, and what's in C now is no longer marked `left out:` in the source or in `re/dead.txt`.
- [ ] `mise run test` passes, with `HasEpisode2` still `false` in the release build.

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
