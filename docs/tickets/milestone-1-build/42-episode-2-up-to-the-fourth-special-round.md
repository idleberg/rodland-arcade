# 42: Episode 2, up to the fourth special round

Status: ready-for-agent

**What to build:** `episode2` runs in C through its third special round, `$12`, and rounds 28 to 31. `episode2` runs about 1,190 instructions of this that aren't in C yet:

- **Special round `$12`:** its step (`$19796`, from the table at `$4B9EE`) and what it calls, up to `$1A268` and from `$1A3B6` to `$1A9E6`.
- **Rounds 28 to 31:** the last kind of enemy shot, `$16` (`$16220`), up to `$165D0`.

N is 64998, the last frame before the fourth special round's code runs.

Episode 2 stays off in the release build, behind `HasEpisode2`. Ticket 25 has the details, and the table that this slice comes from.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 41 (Episode 2, up to the third special round).

- [ ] `episode2`'s C frontier is at or past 64998.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run coverage` passes, and what's in C now is no longer marked `left out:` in the source or in `re/dead.txt`.
- [ ] `mise run test` passes, with `HasEpisode2` still `false` in the release build.
