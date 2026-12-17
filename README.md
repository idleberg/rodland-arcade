# Rod-Land arcade port

A native port of the arcade Rod-Land (Jaleco, 1990, Mega System 1 type A), translated routine by routine from the original 68000 code.

No game data is included. The port needs the game's ROM.

Work in progress: see `docs/tickets/`.

## Licence

CC0 1.0 (`LICENSE.md`). The licence covers this repo's own work. Rod-Land and its program are Jaleco's. Code ported from MAME stays BSD-3-Clause and says so in its file; `THIRD-PARTY-NOTICES.txt` lists it with the other third-party code that release builds include.

## Building

With [mise](https://mise.jdx.dev): `mise install`, then `mise run test` to build and test, and `mise run play` to run. `hk install --mise` sets up the git hooks.

## Reference runs

These need MAME (`brew install mame`; set `MAME_BIN` if it's somewhere other than `mame` on the `PATH`). `mise run mame` plays the set. `mise run record <run>` plays it and records the inputs, and `mise run capture <run> <last frame>` replays them headless and dumps RAM after every frame to `work/ref/<run>/`. `tools/capture.lua` documents the dump layout.

## Ghidra and ReVa

These need Ghidra 12.2 and Java 25 (`brew install ghidra openjdk@25`). Set `GHIDRA_HOME` (the folder with `ghidraRun`) and `JAVA_HOME` in `mise.local.toml`. `mise run import` rebuilds the Ghidra project in `work/ghidra/` from `out/main.bin` and `out/sound.bin` and applies the names in `re/symbols.txt` and `re/symbols-sound.txt`. It throws away any name that hasn't been exported. `mise run ghidra` opens the project, and `mise run symbols-export` writes its names back.

Agents work in the open project through [ReVa](https://github.com/cyberkaida/reverse-engineering-assistant), registered in `.mcp.json`. `mise run reva` installs the pinned extension. The first time you open Ghidra, turn on the plugins: in the project window, File → Configure, the plug icon, check "ReVa Application Plugin". In the CodeBrowser, do the same for "ReVa Plugin", then File → Save Tool. With `main.bin` open in the CodeBrowser, ReVa serves the project on `localhost:8080`. Save the project (File → Save) and close Ghidra before `mise run symbols-export`.
