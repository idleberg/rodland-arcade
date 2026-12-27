# 43: Episode 2, the fourth special round

Status: ready-for-agent

**What to build:** `episode2` runs in C through its fourth special round, `$13`: its step (`$599AC`, from the table at `$4B9EE`) and what it calls, up to `$5DF10` and from `$5E02A` to `$5E104`, and its branches at `$4FD4C`, `$4FD5A` and `$5672A` in what the special rounds share.

`episode2` runs about 3,015 instructions of this that aren't in C yet, more than twice as many as in any other slice of episode 2. About a third of them are repeats: from `$5B582` to `$5D2C0` there are nine copies of one routine of about 121 instructions. Four have the same instructions in the same order, four differ by up to five instructions, and the last (`$5CF0E`) is longer. Only the instructions were compared, not their operands. In C they can be one function if the operands allow it, with the cycles still charged at each copy's own addresses.

N is 77911, the last frame before the story after this round.

Episode 2 stays off in the release build, behind `HasEpisode2`. Ticket 25 has the details, and the table that this slice comes from.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 42 (Episode 2, up to the fourth special round).

- [ ] `episode2`'s C frontier is at or past 77911.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run coverage` passes, and what's in C now is no longer marked `left out:` in the source or in `re/dead.txt`.
- [ ] `mise run test` passes, with `HasEpisode2` still `false` in the release build.
