# 04: MAME reference runs

Status: ready-for-agent

**What to build:** The developer can play the original in MAME, record a run, and replay it headless to get per-frame RAM dumps. Those dumps are the reference every parity check compares against (ADR 0005).

- mise tasks:
  - `mame`: play the set from ticket 02.
  - `record <run>`: play and record MAME's input log under the gitignored `work/`.
  - `capture <run> <last frame>`: replay that log headless, with no throttle and no video, and dump work RAM, scroll RAM, sprite RAM and palette after each frame.
- The dump is done by a MAME Lua autoboot script, committed as source. The dump format is a simple binary layout documented in the script, so a C reader can `memcmp` address ranges against it later.
- MAME is installed through Homebrew. The tasks read its path from an env var with a sensible default, the way rodland-port reads `FSUAE_BIN`.

**Blocked by:** 01 (Toolchain skeleton), 02 (Provide the romset).

- [ ] `mise run record smoke` records a short run that reaches gameplay.
- [ ] `mise run capture smoke <n>`, run twice, gives byte-identical dumps. Replay is deterministic.
- [ ] The dumped work RAM changes from frame to frame during gameplay, so the right region is being dumped.
- [ ] The recording and the dumps stay under `work/`, and `git status` shows neither.

## Comments
