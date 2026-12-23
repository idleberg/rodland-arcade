# 10: Attract up to the demo

Status: ready-for-human

**What to build:** `attract` runs in C up to the frame the first demo starts: `attract_loop` (`$23EC`) and the attract states it dispatches through the table at `$2566`, `$2576`, `$2630` and `$2B8A` (`docs/research/frame-scheduling.md`). The demo, state 2 (`$2C58`), is ticket 11's.

- From ticket 09: the demo-sounds switch in `sound_update`, if this slice translates it.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 02 (Boot).

- [ ] `attract`'s C frontier is at or past the frame the first demo starts.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-23, implementation:** attract is C from power-on to the first demo. `src/attract.c` has the loop and states 0, 1 and 3 (story, title, high scores), `src/sound.c` has `sound_update` with the demo-sounds switch, and the tile maps and the title's palette cycle are in `src/game.c`. The demo and the game run on the original through `call_original`.

- **Box 1 is open.** `attract`'s C frontier is 1723, the last frame before the demo: the demo's first tick runs in frame 1724. Reaching 1724 means translating that tick (about 250 instructions, among them the start of `round_scroll_in`), which is ticket 11's code. Either N is 1723 and the box can be ticked, or that tick moves here.
- **Box 2 was failing before this ticket**, on `episode1`, `episode2` and `freeplay`, with nothing translated too. There were two causes, both fixed:
  - The mask missed `VBLANK_FLAG` in a frame where MAME dumped in the middle of `wait_vblank`'s `clr.w` (ADR 0007).
  - Musashi counts a long `add`, `sub`, `and` or `or` from a register 2 cycles short (`docs/research/cpu-timing.md`). `fill_words`' charge had the same error. Only `add.l Dn,Dn` is backed by a run, the rest by the 68000 manual.

  Model misses are now 0 (`attract`), 0 (`smoke`), 1 (`freeplay`), 1 (`episode1`) and 2 (`episode2`).
- **Left out as dead:** `main` sets `$F0D7A` to 1 and `$F3012`, `$F3014` and `$F3016` to 0, and nothing else writes them. The branches for other values aren't in the C.
- **Block coverage** was checked with a throwaway `charge()`: every block this ticket's C names is reached by a master run or a differential test.
- The hybrid: `call_original` takes the real return address, because the demo waits for frames while it's on the stack. `hybrid_run` leaves by `longjmp`, because `attract_loop` never returns.
- The new names went straight into `re/symbols.txt`, because ReVa wasn't reachable. `mise run import` brings them into Ghidra. It drops any name not yet exported.
- Not run here: CI on Linux and Windows.
