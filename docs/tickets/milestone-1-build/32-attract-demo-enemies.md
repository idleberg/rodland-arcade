# 32: Attract demo, the enemies

Status: done

**What to build:** `enemies_step` (`$12FDC`) runs in C, with the enemy routines up to `$14EAC`, `$1690A` and `$16992`. The demos reach about 1,140 instructions of it. It's the last of the demo's parts, so it takes `attract` to its last frame, 8000. Special rounds (`$F3050` not 0, `ROUND` negative) take branches no demo reaches. A routine only they call can stay on the original.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 29 (Attract demo, the collisions), 30 (Attract demo, the players), 31 (Attract demo, the objects).

- [x] `attract`'s C frontier is at or past frame 8000.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-26, implementation:** the enemies are in the new `src/enemies.c`, with a test group of their own, `diff_enemies`.

- **`attract` runs in C to its last frame**, 8000.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **Still on the original:** the other kinds' own routines for a frame of their animation and for their shots, `$14EAE` on. `call_original_enemy` hands them their registers. The third demo of each episode has such kinds, so a longer run than `attract` leaves C there.
- **The original's quirks, kept:**
  - The second shot's range test for kinds `$1611` and `$1612` is the wrong way round, and passes only past the screen's edge.
  - A warp door is ignored if its other side is at the same height.
  - The late enemies' first record is stored 12 bytes in, so they can't turn back properly.
  - A fall halves only the low word of the speed.
- **Left out as dead:**
  - the routines for the stick straight up or down, and `$147F6` for opposite ways
  - what nothing calls: `$1306C`, `$146E2`, `$146F0`, `$14794`, `$147DA`, `$147E8`, `$149DA`
  - code after a `bra`: `$139D8`, `$14ABE`
  - angle checks and carries that can't happen
- **Block coverage** was checked with a throwaway trace: a differential test runs every other block.
- **The registers handed to the original** are compared in the tests, but not the stack depth, which only moves the dead stack.
- The new names went straight into `re/symbols.txt`. `mise run import` brings them into Ghidra. It drops any name not yet exported.
- Not run here: CI on Linux and Windows.
