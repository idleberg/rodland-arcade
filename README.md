# Rod-Land arcade port

A native port of the arcade Rod-Land (Jaleco, 1990, Mega System 1 type A), translated routine by routine from the original 68000 code.

No game data is included. You need your own copy of the MAME `rodland` romset.

Work in progress: see `docs/tickets/`.

## Building

With [mise](https://mise.jdx.dev): `mise install`, then `mise run test` to build and test, and `mise run play` to run. `hk install --mise` sets up the git hooks.

## Reference runs

These need MAME (`brew install mame`; set `MAME_BIN` if it's somewhere other than `mame` on the `PATH`). `mise run mame` plays the set. `mise run record <run>` plays it and records the inputs, and `mise run capture <run> <last frame>` replays them headless and dumps RAM after every frame to `work/ref/<run>/`. `tools/capture.lua` documents the dump layout.
