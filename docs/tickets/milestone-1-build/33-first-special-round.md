# 33: The first special round, its boss

Status: ready-for-agent

**What to build:** What episode 1's first special round has in place of the flowers runs in C: its step (`$524DC`, from the table at `$4B9D2`), with everything it calls from `$5031C` to `$53246`. `episode1` reaches about 1,370 instructions of it. What it shares with the later special rounds, such as `$5061A`, is worth keeping apart from what's its own.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 22 (Episode 1, early rounds).

- [ ] In `episode1`'s first special round, frames 7044 to 9945, Musashi runs nothing from `$5031C` to `$53246`.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.
