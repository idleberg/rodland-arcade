# 02: Choose the episode in the launch screen's options

Status: ready-for-agent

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

- [ ] Options on the launch screen has the Episode line, and it changes from the keyboard and from a gamepad.
- [ ] The menu over a paused game and the one over a network game have the same Options as before.
- [ ] The setting is still there after quitting and starting again. A value other than 1 or 2 in the config is skipped and logged.
- [ ] Set to 2, the title shows episode 2, and a game starts with its story and round 1. The next game after that one and a reset stay on it.
- [ ] The code on the start screen does nothing in either episode, and the ending of episode 1 doesn't show it. The ending takes as long as before.
- [ ] A test plays a whole game of episode 2 on both hosts, through the last special round and the staff roll to its end. The one of episode 1 still ends after "End".
- [ ] With the flag off, the code works and the ending shows it, and the differential tests pass unchanged.
- [ ] A network game plays episode 1 on both machines, whatever each has set.
- [ ] The log of a network game replays the same on both hosts.
- [ ] Parity is untouched: `mise run parity` reports what it did before.
- [ ] The README has the setting at the launch screen, and the missing code under the differences from the original. The glossary (Episode, Launch screen), ADR 0012 (this DIP switch is now a setting) and ADR 0014 (the log's lines) are updated.
- [ ] `mise run test` passes.
- [ ] Played by hand: episode 2 from the option into its first rounds, and the option still set at the next start.
