# Rod-Land

A native port of the arcade game *Rod-Land* (Jaleco, 1990) to macOS, Windows and Linux. The game code is translated to C, routine by routine, from the original 68000 program, and it runs on SDL3.

It plays episode 1 through to its ending. Episode 2 is translated too, but switched off in the release build.

> [!NOTE]
> This is an unofficial fan project. It isn't affiliated with or endorsed by Jaleco or any other rights holder of *Rod-Land*, and it doesn't include any game data.

## Game data

The port needs the game's ROM, and reads all graphics, sound and levels from it. The files are only ever read, never changed. They're recognised by their contents, so their names don't matter, and they can be in subfolders or zips.

The port finds the ROM's folder in this order:

1. the path given on the command line
2. the path in the environment variable `RODLAND_ROMSET`
3. the path it remembered from the last time you picked one
4. a folder dialog that asks you for it

## Building

You need [mise](https://mise.jdx.dev) and a C and C++ compiler. mise provides CMake and Ninja, and SDL3 and the other libraries are downloaded during the build. On Linux, SDL3 also needs the development packages that [ci.yml](.github/workflows/ci.yml) installs.

```sh
mise run build      # builds build/Rod-Land.app on macOS, build/rodland elsewhere
mise run play       # builds and starts the game
mise run play-dev   # builds and starts the dev build, with episode 2 switched on
```

The dev build runs the original's test mode, which isn't translated, on a 68000 emulator. The release build is all translated code. As episode 2 is switched off there, the code for it on the start screen does nothing, and the ending doesn't show it.

The release archives aren't signed. macOS blocks the app the first time: allow it in System Settings → Privacy & Security → Open Anyway. On Windows it's More info → Run anyway.

## Development

`mise run test` builds and runs the tests. Tests that need the ROM read it from `$RODLAND_ROMSET` and skip without it. `mise run parity` replays the input logs in `tests/fixtures/` and compares the port with MAME's [reference runs](docs/development.md#reference-runs), frame for frame. `hk install --mise` sets up the git hooks.

Reverse engineering needs a few more tools. Set their paths in a `mise.local.toml` (gitignored):

```toml
[env]
RODLAND_ROMSET = "/path/to/rom"
MAME_BIN = "/path/to/mame"        # reference runs: mise run mame, record, capture
GHIDRA_HOME = "/path/to/ghidra"   # mise run ghidra, import, symbols-export
JAVA_HOME = "/path/to/jdk"        # for Ghidra
```

- [docs/development.md](docs/development.md): reference runs, parity, Ghidra and releases
- [GLOSSARY.md](GLOSSARY.md): the project's terms
- [docs/adr/](docs/adr/): the decisions that are hard to reverse
- [docs/tickets/](docs/tickets/): what's done and what's next
- [re/](re/): symbol names (`symbols.txt` and `symbols-sound.txt`, the single source of truth)
- [AGENTS.md](AGENTS.md): conventions, for people and coding agents

## Launch screen

The port opens on a launch screen, and the game starts only when you pick **Play**. The keys and buttons are the [menu's](#menu).

- **Play** starts the game.
- **Options** has the menu's settings: fullscreen, volume and controls.
- **Quit** ends the program, and so does going back from the first page.

## Controls

- **Player 1:** the first gamepad: D-pad or left stick, and the south button (A) and east button (B) for buttons 1 and 2.
- **Player 2:** the keyboard: the arrow keys, and Z and X for buttons 1 and 2. Or the second gamepad, with the same buttons as the first.
- **Button 1** is the rod. It also starts a game, joins one that's on, and continues from the CONTINUE screen, each as the player whose button it is.
- **Button 2** is the ladder. On the CONTINUE screen, each press takes one off the countdown, for either player.
- **F3** resets the game. **F11** or **Alt+Enter** toggles fullscreen.

Without a gamepad, press Z to play as player 2. To play as player 1, or with two on the keyboard, set player 1's keys under Options, on the launch screen or in the [menu](#menu).

The game is on free play, so it needs no coins and has no start button.

## Menu

During the game, Escape or the gamepad's Guide button opens the menu, and so does leaving the window. The game waits while it's open. Move with the arrow keys or the D-pad, and pick with Return, Space or Z, or on the gamepad with Start or the south button (A). Escape, Guide or the east button (B) goes back, and closes the menu from its first page. Left and right change a value in `< >`, and so does picking it.

- **Options** has **Fullscreen**, **Volume** and **Controls**. They're all remembered for the next run.
- **Controls**, under Options, changes the keys and buttons of one player at a time. **Player** switches to the other one, and **Defaults** puts back both players'. The D-pad and left stick always move.
- **Reset** restarts the game, and **Quit** ends it.

The settings are kept in `config.txt`, in the game's settings folder:

- macOS: `~/Library/Application Support/rodland-arcade/`
- Windows: `%APPDATA%\rodland-arcade\`
- Linux: `~/.local/share/rodland-arcade/`

The menu rewrites the whole file, so comments added to it are lost.

## Licence

[CC0 1.0](LICENSE.md), for this repo's own work. Rod-Land and its program are Jaleco's. Code ported from MAME stays BSD-3-Clause and says so in its file. [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt) lists it with the other third-party code that release builds include.
