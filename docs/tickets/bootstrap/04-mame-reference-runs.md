# 04: MAME reference runs

Status: done

**What to build:** The developer can play the original in MAME, record a run, and replay it headless to get per-frame RAM dumps. Those dumps are the reference every parity check compares against (ADR 0005).

- mise tasks:
  - `mame`: play the set from ticket 02.
  - `record <run>`: play and record MAME's input log under the gitignored `work/`.
  - `capture <run> <last frame>`: replay that log headless, with no throttle and no video, and dump work RAM, scroll RAM, sprite RAM and palette after each frame.
- The dump is done by a MAME Lua autoboot script, committed as source. The dump format is a simple binary layout documented in the script, so a C reader can `memcmp` address ranges against it later.
- MAME is installed through Homebrew. The tasks read its path from an env var with a sensible default, the way rodland-port reads `FSUAE_BIN`.

**Blocked by:** 01 (Toolchain skeleton), 02 (Provide the romset).

- [x] `mise run record smoke` records a short run that reaches gameplay.
- [x] `mise run capture smoke <n>`, run twice, gives byte-identical dumps. Replay is deterministic.
- [x] The dumped work RAM changes from frame to frame during gameplay, so the right region is being dumped.
- [x] The recording and the dumps stay under `work/`, and `git status` shows neither.

## Comments

**2026-12-17, implementation:** `mise run mame`, `record <run>` and `capture <run> <last_frame>` are in `mise.toml`; `tools/capture.lua` dumps the RAM and documents the layout. What's left is for a human: play `mise run record smoke` to gameplay, which ticks the first box and makes this ticket done.

- MAME 0.289 from Homebrew. `MAME_BIN` overrides `mame`.
- MAME doesn't find the parent files at the top of ticket 02's split folder, so a hidden `mame-roms` task symlinks `work/mame/roms/rodland` to the folder and `work/mame/roms/rodlanda` to its clone subfolder.
- MAME runs inside `work/mame`, so its `cfg/`, `nvram/` and `inp/` stay there. Recordings are `work/mame/inp/<run>.inp`. `record` refuses to overwrite one. `record` and `capture` pass `-noreadconfig` and keep each run's cfg (DIP switches, input mapping) in `work/mame/cfg/<run>/`, so neither a `mame.ini` nor a DIP change made later in `mise run mame` can make a replay differ from its recording. A new run starts with the default DIPs and keys.
- Each dump is `work/ref/<run>/<n>.bin`, 0x1E800 bytes: palette `$088000`, sprite RAM `$08C000` (not `$08E000`: MAME's map for this set puts `objectram` there), scroll RAM `$090000-$09BFFF`, work RAM `$0F0000-$0FFFFF`, each byte at its 68000 address. The ranges were read off MAME's own address map.
- `capture` fails when the recording ends before the last frame asked for.
- Verified with a scripted recording (a Lua script inserts a coin, starts, then walks and fires; 2000 frames). Capturing 1900 frames twice gave byte-identical trees. Work RAM changes by 45-66 bytes per frame during play, and a snapshot of frame 1500 shows scene 1 in progress. `git status` shows nothing under `work/`.

**2026-12-20, resolution:** milestone 1's `smoke` run (build ticket 04) is recorded and captured, which ticks the first box.
