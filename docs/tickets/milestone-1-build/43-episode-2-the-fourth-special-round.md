# 43: Episode 2, the fourth special round

Status: done

**What to build:** `episode2` runs in C through its fourth special round, `$13`: its step (`$599AC`, from the table at `$4B9EE`) and what it calls, up to `$5DF10` and from `$5E02A` to `$5E104`, and its branches at `$4FD4C`, `$4FD5A` and `$5672A` in what the special rounds share.

`episode2` runs about 3,015 instructions of this that aren't in C yet, more than twice as many as in any other slice of episode 2. About a third of them are repeats: from `$5B582` to `$5D2C0` there are nine copies of one routine of about 121 instructions. Four have the same instructions in the same order, four differ by up to five instructions, and the last (`$5CF0E`) is longer. Only the instructions were compared, not their operands. In C they can be one function if the operands allow it, with the cycles still charged at each copy's own addresses.

N is 77911, the last frame before the story after this round.

Episode 2 stays off in the release build, behind `HasEpisode2`. Ticket 25 has the details, and the table that this slice comes from.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 42 (Episode 2, up to the fourth special round).

- [x] `episode2`'s C frontier is at or past 77911.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run coverage` passes, and what's in C now is no longer marked `left out:` in the source or in `re/dead.txt`.
- [x] `mise run test` passes, with `HasEpisode2` still `false` in the release build.

## Comments

**2026-12-28, implementation:** the fourth special round has a brain under a glass dome, on layer 2, with two arms of ten beads each, the last one a claw. The arms are the round's 20 objects, five of which have their turn each tick. The brain floats along half circles while the arms swing. Now and then the arms draw in, come off, and fly down and up again, three to six times. One time in five they come down once instead, stay that long for a few swings, and then fly back up. Blows to the dome and to the beads count together, and a bead that's hit makes its arm draw in. Once the brain is beaten, or when the time is up, the beads blow up, and then the dome does in stages. It's in `src/bosses2.c`, after the third one.

- **`episode2` runs in C to frame 77911**, from 64998.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **The nine copies are one:** `bead_reaches` and `bead_swings`, with a table of where each copy's parts are. The nine aren't quite alike, and the differences below are kept.
- **Slips of the original's**, kept. The left arm's third bead draws in at both speeds at once. The left arm's last two beads draw in by what the right arm does. While the right arm's third or ninth bead has no reach yet, it runs on into the left one's code and takes that one's reach. A blow to an arm in flight counts, but never as the last one.
- **Shared, not copied:** the face is drawn by the sixth boss's code, and the names that both episodes' enemies use moved from `src/bosses.c` to `src/actors.h`. `SWING_BACK` is now `SWING_BACKWARD`, there and in `re/symbols.txt`, as the players have a state of that name.
- **Left out of the C, as it can't be reached:** a share of the objects past the fourth (`$4BC92`), a blow to an arm in flight while the arms are on (`$5D750`), and a bead that isn't there (`$59C36`). They're in `re/dead.txt` with their reasons.
- **Tests:** `diff_brain` runs the round from any state, over three ticks in each of 4,000 layouts. A quarter of them step through each stage of its end at every value of its clock. A throwaway build showed that they run every new line and both ways of every new branch.
- **Names:** the new ones went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.
