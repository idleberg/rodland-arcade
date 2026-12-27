# Rod-Land arcade port

A native port of the arcade Rod-Land (Jaleco, 1990, Mega System 1 type A), translated routine by routine from the original 68000 code.

No game data is included. The port needs the game's ROM.

Work in progress: see `docs/tickets/`.

## Licence

CC0 1.0 (`LICENSE.md`). The licence covers this repo's own work. Rod-Land and its program are Jaleco's. Code ported from MAME stays BSD-3-Clause and says so in its file; `THIRD-PARTY-NOTICES.txt` lists it with the other third-party code that release builds include.

## Building

With [mise](https://mise.jdx.dev): `mise install`, then `mise run test` to build and test, and `mise run play` to play. `hk install --mise` sets up the git hooks.

`play` is the release build, which is all translated code. It has episode 1. Episode 2 isn't translated yet, so the code for it on the start screen does nothing, and the ending doesn't show it. `mise run play-dev` plays the dev build, which has both: it runs what isn't translated on a 68000 emulator.

Both look for the ROM's folder on their command line (`mise run play <folder>`), in `RODLAND_ROMSET`, and in the config, then ask for it.

| | Player 1 | Player 2 |
| --- | --- | --- |
| Move | arrows | |
| Buttons 1 and 2 | Z and X | |
| Start | 1 | 2 |

The first gamepad is player 1 too and the second player 2: D-pad or left stick, South, East and Start. F3 resets, and F11 or Alt+Enter toggles fullscreen.

Esc or the Guide button opens the menu, as does leaving the window, and the game waits while it's open. The arrows or D-pad move, Z or South picks, and Esc or East goes back. Controls changes the keys and buttons above; the D-pad and left stick always move. The settings are in `config.txt`, in `~/Library/Application Support/rodland-arcade/`, `%APPDATA%\rodland-arcade\` or `~/.local/share/rodland-arcade/`. The menu rewrites the whole file, so comments added to it are lost.

## Releases

A `v*` tag builds an archive each for macOS (Intel and Apple Silicon), Windows and Linux, and attaches them to a GitHub release (`.github/workflows/release.yml`). Run the workflow by hand to get the archives without a release.

They aren't signed. macOS blocks the app the first time: allow it in System Settings → Privacy & Security → Open Anyway. On Windows it's More info → Run anyway.

## Reference runs

These need MAME (`brew install mame`; set `MAME_BIN` if it's somewhere other than `mame` on the `PATH`). `mise run mame` plays the set. `mise run record <run>` plays it and records the inputs. `mise run capture <run> [last frame]` replays them headless, to the last frame or to the recording's end. With no recording, it runs with no input to the last frame, which it then needs. It writes the run's packed reference to `work/ref/<run>/` and its input log to `tests/fixtures/<run>.log`, which is committed. It refuses to run on a MAME version other than the one the committed log names. `tools/capture.lua` documents both. Add a `SHOT <frame>` line to the log for a screenshot at that frame in the next capture.

`mise run parity <run>` replays the input log on the hybrid dev build, from reset, and compares it with the reference (`tools/parity.c`). At each `SHOT` frame it also draws the picture and compares it with MAME's screenshot, pixel for pixel. `mise run test` runs it on `attract` when that reference is there. It also plays the input logs of episode 1, and a whole game to the ending, on the release build and the hybrid, and checks that they're the same at every frame, but for episode 2's code, which only the hybrid's ending shows (`tests/test_release.c`). `mise run charges <start> <end>` prints the cycle charges for the basic blocks of a routine in `out/main.bin`, for its translation.

`mise run coverage` replays every run, runs the differential tests, and lists what the port still lacks (`tools/coverage.c`): calls into the emulator, blocks of the original that nothing has run, and those that no input can reach. The reasons for the last are in `re/dead.txt`.

## Ghidra and ReVa

These need Ghidra 12.2 and Java 25 (`brew install ghidra openjdk@25`). Set `GHIDRA_HOME` (the folder with `ghidraRun`) and `JAVA_HOME` in `mise.local.toml`. `mise run import` rebuilds the Ghidra project in `work/ghidra/` from `out/main.bin` and `out/sound.bin` and applies the names in `re/symbols.txt` and `re/symbols-sound.txt`. It throws away any name that hasn't been exported. `mise run ghidra` opens the project, and `mise run symbols-export` writes its names back.

Agents work in the open project through [ReVa](https://github.com/cyberkaida/reverse-engineering-assistant), registered in `.mcp.json`. `mise run reva` installs the pinned extension. The first time you open Ghidra, turn on the plugins: in the project window, File → Configure, the plug icon, check "ReVa Application Plugin". In the CodeBrowser, do the same for "ReVa Plugin", then File → Save Tool. With `main.bin` open in the CodeBrowser, ReVa serves the project on `localhost:8080`. Save the project (File → Save) and close Ghidra before `mise run symbols-export`.
