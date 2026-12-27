# 40: Episode 1, the ending

Status: done

**What to build:** `episode1` runs in C to its last frame: the ending (`$4572`, `$46EC`, `$21916` to `$22190`), and back to attract. `episode1` reaches about 300 instructions of it, 54 of them the end of the game (`$77A6`), which is in C for the other ways there. The entry of a name in between is in C too (ticket 26). The staff roll's code is around `$28250`–`$283A8`, reached from a branch at `$281F8`, and isn't traced yet (`docs/research/video-features.md`, open questions). `episode1` doesn't run it.

**Blocked by:** 39 (Episode 1, the last boss's last form).

- [x] `episode1`'s C frontier is at or past its last frame.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-27, implementation:** the ending is a scene of the story with four pages: Tam and Rit find their mother, she thanks them, the demon is locked away, and "End". While the last page is up, the code for the other episode comes up under it. If the episode was chosen with that code, the last page is left out, and the game goes on to the other episode instead of ending. The scene is in `src/attract.c`, with the others. The way into it and out of it is in `src/session.c`.

- **`episode1` runs in C to frame 77552**, its last, from 74611. The entry of a name and attract after it were in C already.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **Shared code:** `$778C`, the end of a game that's been won, is trapped in the hybrid too, so episode 2's ending, still on the original, goes on in C from there.
- **Still on the original**, for ticket 25: episode 2's ending (`$4650`), and what comes after either ending on the way to the other episode (from `$468A` on, with the scenes at `$21AEC` and `$21B40`). A game of episode 1 gets there only if it was chosen with the code. `episode1` doesn't, and it doesn't run the staff roll either, which still isn't traced.
- **Tests:** `diff_attract` covers the ending's scene, both ways, and `diff_session` runs it whole, from round 32 to the end of the game or on to the other episode, with the button and without. They cover what no master run reaches: the ending that leads on. A throwaway build showed that the tests run every new line, and that every block address charged in the new code is one the original runs, in the same order and at the same cycle.
- **Names:** the new ones went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.
