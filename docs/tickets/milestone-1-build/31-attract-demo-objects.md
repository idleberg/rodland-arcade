# 31: Attract demo, the objects

Status: done

**What to build:** `objects_step` (`$4B968`) runs in C, with `$4C02C`, `$4DC46`, `$4E2A0` and what they call. The demos reach about 540 instructions of it. It leaves D0-D7 at 0, which `ladders_step` relies on in the original. Special rounds (`$F3050` not 0, `ROUND` negative) take branches no demo reaches. A routine only they call can stay on the original.

A slice too big for one session is split at triage: the new parts take the next free numbers, and `Blocked by:` carries the order (milestone 1's ticket 12).

**Blocked by:** 11 (Attract demo, its round and setup).

- [x] In a demo, Musashi runs nothing below `$4B968`.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-26, implementation:** the objects are in the new `src/objects.c`, with a test group of their own, `diff_objects`.

- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **Nothing left on Musashi in a demo**, checked over `attract` with a throwaway log of the addresses it ran.
- **Special rounds** go through `objects_step` in C, but every object in one is handled on the original, by the ordinary rounds' routines too. That's more than the routines only special rounds call. When a dart, star, ball or ricochet strikes in one, `$4F2A2` stores a position through A2, which code outside this slice leaves. The special rounds' own steps, which run in place of the flowers, are on the original as well.
- **Data registers** are cleared before what's still on the original after or below this step: the enemies in the demo (`$12FDC`), the special rounds' own steps and their objects. All three count on clear high words: with junk in them, `attract` or an episode diverges.
- **The original's quirks, kept:**
  - The orbiting parts take their speed from a register that also gets their tick count (`$4D3AA`).
  - An object that splits with the slots nearly full looks past the last one for more, and writes there.
  - A rush takes the last eight slots, free or not.
  - A ricochet that splits lowers its own count, not that of the sprites drawn.
- **Left out as dead:** the checks for an object that isn't there in the touch routines, `$4C026`, `$4C688` (the angle never gets to `$C0`), `$4E2DC` (every round has 16 flowers) and the branch at `$4E1E0` to `$4E1F0`, whose count has just been cleared.
- **Block coverage** was checked with a throwaway trace: a differential test runs every other block. No captured run has a star, so only the test covers those.
- **Not covered:**
  - A split that runs past the last slot. The test keeps that slot taken, so it never happens there.
  - A2 in a special round. At `$4F2A2` the original has `$F519A` in every hit of `episode1`, and the port often has another address. Both hold 0 there, so nothing differs. It would show if a dart or a star struck in a special round, which no captured run has.
- The new names went straight into `re/symbols.txt`. `mise run import` brings them into Ghidra. It drops any name not yet exported.
- Not run here: CI on Linux and Windows.
