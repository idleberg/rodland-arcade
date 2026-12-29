# Development

How to work on the port with MAME and Ghidra. The [README](../README.md#development) has the setup, and `mise tasks` lists every task.

## Reference runs

These need MAME (`brew install mame`; set `MAME_BIN` if it's somewhere other than `mame` on the `PATH`). `tools/capture.lua` documents the formats of both outputs.

- `mise run mame` plays the set.
- `mise run record <run>` plays it and records the inputs.
- `mise run capture <run> [last frame]` replays a recording headless, to the last frame or to the recording's end. With no recording, it runs with no input to the last frame, which it then needs.

`capture` writes the run's packed reference to `work/ref/<run>/` and its input log to `tests/fixtures/<run>.log`, which is committed. It refuses to run on a MAME version other than the one the committed log names. Add a `SHOT <frame>` line to the log for a screenshot at that frame in the next capture.

## Parity and tests

`mise run parity <run>` replays the input log on the hybrid dev build, from reset, and compares it with the reference (`tools/parity.c`). At each `SHOT` frame it also draws the picture and compares it with MAME's screenshot, pixel for pixel.

`mise run test` runs parity on `attract` when that reference is there. It also plays the input logs of episode 1, and a whole game to the ending, once like the original and once with the port's changes to it, on the release build and the hybrid, and checks that they're the same at every frame, but for the password for episode 2, which only the hybrid's ending shows, as the release build has that episode switched off (`tests/test_release.c`).

With the ROM, `mise run test` also has two copies play each other over loopback (`netplay_data`): one session that's made to desync, then a longer one with a fifth of the packets lost. The input log of the longer one is then replayed on both hosts (`release_netplay`). `RODLAND_NET_DROP=<percent>` drops that share of a copy's outgoing packets in any network game.

After a desync, compare the two machines' `net-host.log` and `net-join.log`, which are in the settings folder. If their inputs are the same, the games differ by themselves: `build/frames_hybrid <log>` replays one and prints a hash of the RAM at each frame, and the first line that differs between the two machines is where they parted. `build/test_release <log> build/frames_hybrid` checks the release build against the hybrid on it.

`mise run coverage` replays every run, runs the differential tests, and lists what the port still lacks (`tools/coverage.c`): calls into the emulator, blocks of the original that nothing has run, and those that no input can reach. The reasons for the last are in `re/dead.txt`.

`mise run charges <start> <end>` prints the cycle charges for the basic blocks of a routine in `out/main.bin`, for its translation.

## Ghidra and ReVa

These need Ghidra 12.2 and Java 25 (`brew install ghidra openjdk@25`). Set `GHIDRA_HOME` (the folder with `ghidraRun`) and `JAVA_HOME` in `mise.local.toml`.

- `mise run import` rebuilds the Ghidra project in `work/ghidra/` from `out/main.bin` and `out/sound.bin`, and applies the names in `re/symbols.txt` and `re/symbols-sound.txt`. It throws away any name that hasn't been exported.
- `mise run ghidra` opens the project.
- `mise run symbols-export` writes its names back. Save the project (File → Save) and close Ghidra first.

Agents work in the open project through [ReVa](https://github.com/cyberkaida/reverse-engineering-assistant), registered in `.mcp.json`. `mise run reva` installs the pinned extension. The first time you open Ghidra, turn on the plugins:

1. In the project window, File → Configure, the plug icon, check "ReVa Application Plugin".
2. In the CodeBrowser, do the same for "ReVa Plugin", then File → Save Tool.

With `main.bin` open in the CodeBrowser, ReVa serves the project on `localhost:8080`.

## Releases

A `v*` tag builds an archive each for macOS (Intel and Apple Silicon), Windows and Linux, and attaches them to a GitHub release (`.github/workflows/release.yml`). Run the workflow by hand to get the archives without a release.
