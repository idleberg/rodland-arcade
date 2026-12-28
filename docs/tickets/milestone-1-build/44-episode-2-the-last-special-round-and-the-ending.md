# 44: Episode 2, the last special round and the ending

Status: done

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

- [x] `episode2`'s C frontier is at or past its last frame.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run coverage` passes, and all it lists as left out is the test mode (ticket 09).
- [x] In the release build, `HasEpisode2` is still `false`: the start screen's code does nothing, and the ending doesn't show the password.
- [x] `mise run test` passes.

## Comments

**2026-12-27, triage:** `test_release` can't play `episode2` while it's switched off, because the release build ignores the code that chooses it. So parity on the hybrid is what checks episode 2, and the release build's own run of it is unchecked until the switch is turned on.

**2026-12-28, implementation:** the last special round is Sequiro, an orb that bounces off the walls. After 24 walls it parts in two, and the newest one parts again after 8 more, up to four. Every twelfth wall swaps an orb's speeds along and up. A blow sends an orb back, and no other counts on it for 48 ticks, but the blows to all four count together. Once they're beaten, each goes to a middle line of the screen and spirals in. When all four are in the middle they blink, break up and fly off. It's in `src/bosses2.c`, after the brain. Both episodes come to it if the episode was chosen with the code: the ending leaves out its last page and goes on to a scene, this round, and a last scene with the staff roll.

- **`episode2` runs in C to its last frame, 91503**, from 77911. That's all of the game: only the test mode is still on Musashi.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **Gone with the last of the original:** `call_original` and its variants, `push_return` and `pop_return`, and all of the hybrid's table of translated routines but the reset and the interrupts, as the test mode calls none of the others (noted in ADR 0009). The test mode has no test of its own, so the dev build from before this ticket and the one after it were played side by side, with random inputs for 20,000 frames: with the service switch on, with it off, and in free play. Memory, but for the dead stacks, and the clock were the same at every frame.
- **A slip of the original's**, kept: while the fourth orb blinks, it has the first one's colours in between, not its own.
- **Left out of the C, as it can't be reached:** a fifth orb (`$59118`), a fifth way to go (`$594CC`), an angle of 0 where it was just set to `$FF` (`$59616`), and the other versions' scenes (`$466A`, `$46D8`). They're in `re/dead.txt` with their reasons.
- **Tests:** `diff_orbs` runs the round from any state, in both episodes, over three ticks in each of 4,000 layouts. `diff_attract` has the new scenes and the staff roll, and each way to start a game now plays a short one, where there was a bare `rts` before. `diff_session` has both endings and the last scene, through to the end of the game. A throwaway build showed that they run every new line, and both ways of every new branch but the one for a build with episode 2 switched off, which `release_data` and the release runs take.
- **Names:** the new ones went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.
