# 11: Attract demo, its round and setup

Status: done

**What to build:** The demo, attract state 2 (`$2C58`), runs in C, with everything in it but the players, the objects, the enemies and the collisions: the round's setup and map, the text around the screen, the ladders, the warp doors and the sprites that move by themselves. A round in the game uses the same routines. The rest of the demo is tickets 29–32.

**Blocked by:** 10 (Attract up to the demo).

- [x] `attract`'s C frontier is at or past frame 1724, the demo's first.
- [x] In a demo, the only calls into the original are `$E60C`, `$4B968`, `$12FDC` and `$1129C`.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-23, triage:** split. The demos run about 4,470 instructions that were still on the original, against about 1,000 in ticket 10. The split is by routine, not by frame, because the demo's second frame already reaches all of them. So the frontier stays at 1724 until the last part, 32, takes it to 8000.

**2026-12-23, implementation:** the demo is in `src/attract.c`, the round in the new `src/round.c`, and the text routines in `src/game.c`.

- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 1 (`freeplay`), 1 (`episode1`) and 2 (`episode2`). All five runs also check the new routines from the game's own calls, still on the original.
- **`round_scroll_in` is whole**, both episodes and every round, though the demos use only a few of its paths.
- **`ROUND` goes negative** in a special round, and several of the round's tables have entries below their start for it.
- **Left out as dead:** the demo's own branch for a negative round, `draw_number`'s lengths other than 2 and 8 with its error text (only the crash screen at `$478` asks for another, and nothing reaches it: every exception vector ends in the loop at `$476`), and the body of `drifters_step`, which no round's table starts.
- **Still on the original:** the name entry's steps, which `hiscore_check` calls through `$1F8AA`. They're the game's, for ticket 21 on.
- **The hybrid:** `push_return` keeps a C caller's return address on the stack while its callee calls the original. Without it, an overrun there isn't found at the reference's USP.
- **Block coverage** was checked with a throwaway `charge()`: every block the new C names is charged by a differential test.
- `P1_SPRITE` was wrong: `$F4120` is where the demo's next inputs are, so it's `DEMO_INPUT` now.
- `test_diff` runs in three groups at once.
- The new names went straight into `re/symbols.txt`. `mise run import` brings them into Ghidra. It drops any name not yet exported.
- Not run here: CI on Linux and Windows.
