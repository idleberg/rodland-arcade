# 44: Episode 2, the last special round and the ending

Status: ready-for-agent

**What to build:** `episode2` runs in C to its last frame, 91503. It runs about 840 instructions of this that aren't in C yet, in this order:

- **The story after special round `$13`:** the way into it (`$465C`, `$46A0`) and its scenes (`$21A94`, `$21AEC`).
- **Special round `$14`:** its step (`$58D8C`, up to `$599AA`), and its branches at `$1AC44` and `$4EF74`.
- **The ending:** the way into it and out of it (`$46BE`, `$46CA`, `$4778`), its scene (`$21B40`) and the staff roll (`$22194` to `$22330`).

This is the last of episode 2, so what's there only because it was missing goes too:

- `game_session` hands no address back to the original any more, so `attract_start` can call it directly.
- The comments on `HasEpisode2` (`src/game.h`, `src/release.c`) say that a build hasn't got episode 2. From here on it means that episode 2 is switched off.
- The README says that episode 2 isn't translated yet, and that the dev build has it because of the emulator. `docs/development.md` and the comment at the top of `tools/coverage.c` mention what's left out for it.

Episode 2 stays off in the release build, behind `HasEpisode2`. Ticket 25 has the details, and the table that this slice comes from.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 43 (Episode 2, the fourth special round).

- [ ] `episode2`'s C frontier is at or past its last frame.
- [ ] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run coverage` passes, and all it lists as left out is the test mode (ticket 09).
- [ ] In the release build, `HasEpisode2` is still `false`: the start screen's code does nothing, and the ending doesn't show the password.
- [ ] `mise run test` passes.

## Comments

**2026-12-27, triage:** `test_release` can't play `episode2` while it's switched off, because the release build ignores the code that chooses it. So parity on the hybrid is what checks episode 2, and the release build's own run of it is unchecked until the switch is turned on.
