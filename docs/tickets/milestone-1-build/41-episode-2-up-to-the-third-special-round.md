# 41: Episode 2, up to the third special round

Status: ready-for-agent

**What to build:** `episode2` runs in C through its second special round, `$11`, and rounds 16 to 27. `episode2` runs about 1,240 instructions of this that aren't in C yet:

- **Special round `$11`:** its step (`$5E108`, from the table at `$4B9EE`) and what it calls, up to `$5F250`; the collisions only it has (`$12CA0` and `$12D22`, up to `$12DAE`); and its branch at `$4EFDE`.
- **Rounds 16 to 27:** the enemies' animation routines from `$15AEA` on and at `$1671E`, and two more kinds of shot, `$10` (`$158B4`) and `$14` (`$15FC4`).

N is 51989, the last frame before the third special round's code runs.

Episode 2 stays off in the release build, behind `HasEpisode2`. Ticket 25 has the details, and the table that this slice comes from.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 25 (Episode 2, up to the second special round).

- [ ] `episode2`'s C frontier is at or past 51989.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run coverage` passes, and what's in C now is no longer marked `left out:` in the source or in `re/dead.txt`.
- [ ] `mise run test` passes, with `HasEpisode2` still `false` in the release build.
