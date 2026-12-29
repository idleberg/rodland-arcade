# 02: Choose the episode in the launch screen's options

Status: ready-for-human

**What to build:** Options on the launch screen has an **Episode** setting, 1 or 2, and it's the only way to choose the episode. The start screen's code does nothing any more, and episode 1's ending doesn't show it.

- **On the launch screen only.** It's the first line of Options there. The menu over a paused game and the one over a network game share that page, but don't have the line.
- **It works like the other settings:** left, right and picking it change it, and it's remembered in the config. The default is episode 1.
- **It sets the DIP switch for the default episode**, which the original reads at boot and again after each game. So the title, attract's demos and every game follow it, and a reset keeps it.
- **After the endings, it's as on an original machine with the factory settings.** Episode 1 stops at its "End" page. Episode 2 goes on to the last special round and the staff roll.
- **The code goes, but not its place in the ending:** the picture stays up as long as before, with nothing under "End".

**It changes the game, so it's behind a flag** (ADR 0001), on the pattern of `FreePlayContinue`: off by default, and turned on only in the two programs that are played. Parity, the differential tests and the replayed logs keep the original's code. A network game's input log says that it was on, and its replay reads that.

Two traps:

- **The DIP switch alone never leads to the last special round.** The original goes on after an ending only if the episode was chosen with the code, and it remembers that apart from the episode. With the flag, starting a game of episode 2 has to set it too.
- **Two machines can have different settings.** Until ticket 03, a network game always plays episode 1, whatever is set. Otherwise it would end as a desync.

Left out: a way back to the launch screen from a local game. Its menu has only Reset and Quit, so changing the episode means starting the program again.

**Blocked by:** 01 (The release build plays episode 2).

- [x] Options on the launch screen has the Episode line, and it changes from the keyboard and from a gamepad.
- [x] The menu over a paused game and the one over a network game have the same Options as before.
- [x] The setting is still there after quitting and starting again. A value other than 1 or 2 in the config is skipped and logged.
- [x] Set to 2, the title shows episode 2, and a game starts with its story and round 1. The next game after that one and a reset stay on it.
- [x] The code on the start screen does nothing in either episode, and the ending of episode 1 doesn't show it. The ending takes as long as before.
- [x] A test plays a whole game of episode 2 on both hosts, through the last special round and the staff roll to its end. The one of episode 1 still ends after "End".
- [x] With the flag off, the code works and the ending shows it, and the differential tests pass unchanged.
- [x] A network game plays episode 1 on both machines, whatever each has set.
- [x] The log of a network game replays the same on both hosts.
- [x] Parity is untouched: `mise run parity` reports what it did before.
- [x] The README has the setting at the launch screen, and the missing code under the differences from the original. The glossary (Episode, Launch screen), ADR 0012 (this DIP switch is now a setting) and ADR 0014 (the log's lines) are updated.
- [x] `mise run test` passes.
- [ ] Played by hand: episode 2 from the option into its first rounds, and the option still set at the next start.

## Comments

**2026-12-29, implementation:** the flag is `EpisodeBySwitch`. The hand test is still open.

- **`shell_launch` now returns the DIP word** that the game powers on with, so `main.c` has no DIP switches of its own any more. It's also where a network game gets episode 1, for ticket 03 to change.
- **The whole game of episode 2** is the test `release_played2`: 70,000 frames with everything on that the played programs have, through special rounds `$10` to `$14` and the staff roll, back to attract. The two hosts are the same at every frame. Without the flag's part in starting a game, it stops at round 33, after the ending. The last special round's orbs only take a real blow of the rod, so the test counts them as nearly beaten once there are four, and the next blow does it.
- **Episode 1's ending** takes as many frames with the flag as without, on both hosts (`test_host`).
- **In `netplay_data`, the joiner has episode 2 set and the netplay host 1.** Both play episode 1, and then each its own in a local game. Without the rule, the two games drift apart by frame 100.
- **Parity's reports** on all five runs are the same as those of a build from before the change, but for the seconds they took.

**2026-12-29, attract's story in episode 2:** with the option on 2, attract still opens with the same story as in episode 1. That's what the original does, not a fault of the option. Nothing is changed for now.

- **There are two stories.** Attract's, right after power-on, is scene 0: the fairies' village, the rod from dad, the rainbow shoes from the elder. The one that starts a game is scene 1 in episode 1 ("Help!!", mom is kidnapped) and scene 6 in episode 2 ("Five years ago.", the pyramid).
- **Only the second one follows the episode.** `attract_story` (`$2576`) never reads `EPISODE`, and it calls `$217DC`, which has scene 0 built in. The ROM has no other scene for attract.
- **The rest of attract does follow it:** the title's number, the demos, and the sprites on the high-score screen.
- **From the ROM's code only:** none of the recorded runs has the DIP switch on episode 2, so this isn't checked against MAME.
- **If it should change:** attract could play scene 6 in episode 2, behind `EpisodeBySwitch`. The same story would then come again when a game starts.
