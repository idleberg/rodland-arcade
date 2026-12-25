# 30: Attract demo, the players

Status: done

**What to build:** `players_step` (`$E60C`) runs in C, with the player routines up to `$1129A` and `$1688C`. The demos reach about 1,260 instructions of it. It calls `$EB2` (`draw_text_wide`), which is `draw_text` for words. Special rounds (`$F3050` not 0, `ROUND` negative) take branches no demo reaches. A routine only they call can stay on the original.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 11 (Attract demo, its round and setup).

- [x] In a demo, Musashi runs nothing below `$E60C`.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-25, implementation:** the players are in the new `src/players.c`, with a test group of their own, `diff_players`. The record offsets they share with the collisions are in `src/actors.h`.

- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **Nothing left on Musashi in a demo**, checked over `attract` with a throwaway log of the addresses it ran. `episode1` and `episode2` still run `$EA2A`, which draws a player's side of the screen for callers outside this slice. Its twin for player 2, `$F0C8`, is on the original too.
- **The original's quirks, kept:**
  - Player 2 standing idle hides player 1's rod (`$1080C`).
  - A catch at a ladder's top makes no sound.
- **Left out as dead:** `$1021A` and `$FA94` (a copy of the ladder button's code), which nothing found refers to, the `nop`s at `$10F62` and `$10FA6`, and `$10F98`, which would need a word above `$7FFF`.
- **Block coverage** was checked with a throwaway trace: a differential test runs every other block.
- **`muls` was 2 cycles short in Musashi** for a positive source. `src/timing.c` corrects it, as measured in MAME (`docs/research/cpu-timing.md`).
- **Not covered:** the bookkeeping services a player joining or going out calls, and the call into the original in `hiscore_check`, run a few words higher on the stack than in the original, as there's no `push_return` around them. An overrun inside one wouldn't be found at the reference's USP. No captured run shows it. The differential tests stub those services.
- The new names went straight into `re/symbols.txt`. `mise run import` brings them into Ghidra. It drops any name not yet exported.
- Not run here: CI on Linux and Windows.
