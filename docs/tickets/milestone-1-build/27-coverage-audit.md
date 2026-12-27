# 27: Coverage audit

Status: done

**What to build:** The check that milestone 1 is feature-complete (milestone 1's ticket 12). A `coverage` tool lists, for the main and the sound program:

1. **Untranslated:** calls from C into Musashi still in the source.
2. **Unverified:** original blocks that a `charge()` in C names but that no master run or differential test ran.
3. **Dead:** a committed allowlist of blocks no input can reach, each with its reason, such as ticket 09's ROM ERROR path.

Each gap in list 2 is closed by a differential test, by a new master run where plain play can reach it, or by a reasoned entry in list 3.

**Blocked by:** 32 (Attract demo, the enemies), 18 (Sound program, the track engine), 21 (Smoke), 24 (Episode 1, late rounds and the ending), 26 (Free play, two players), and any slice split from these.

- [x] `coverage` prints the three lists for both programs.
- [x] Lists 1 and 2 are empty, and every entry in list 3 has a reason.
- [x] `mise run test` passes.

## Comments

**2026-12-27, implementation:** `mise run coverage` replays the five master runs and runs the differential tests, about 70 s in all, then prints the three lists: 8 calls and 15 blocks untranslated, none unverified, 142 dead. It exits 1 while either of the first two has anything in it.

- **To decide:** list 1 can't be empty while tickets 09 and 25 are deferred, so the second box stays open. Everything in it is theirs. Either they're done first, or milestone 1 leaves episode 2 and the test mode out, and then ticket 28 needs another way for the release build to link.
  - Ticket 09: the call in `src/boot.c`, and `$232C`.
  - Ticket 25: the other 7 calls, in `src/attract.c`, `src/collisions.c`, `src/enemies.c` and `src/objects.c`, and the other 14 blocks, which `episode2` runs on the original.
- **How it finds gaps:** the hosts write down each block the C charges and each instruction Musashi runs (`src/cover.c`). From every instruction that ran, `tools/coverage.c` follows the branches, calls and returns to the ones that never did. That's stricter than the blocks a `charge()` names, because it also finds what the C leaves out.
- **Dead blocks** are in `re/dead.txt`, each with its reason. The tool complains about an entry that did run, or that nothing leads to.
- **The bookkeeping screen is in C** (`$1608`, in `src/vblank.c`). Ten inputs on the title bring it up, and it was the one call into Musashi that belonged to no ticket. Services 2, 5, 6 and 9 of `bookkeeping_call` have no caller in the program and are left out.
- **New differential tests:** the bookkeeping screen, inputs that bounce, a RAM that fails the power-on test, points that carry through every digit of a score, and each FM connection in the sound program. `test_diff` now also fails if the port charges a block that the original didn't run. No test had such a block.
- **`boss7`'s test** could have the rocks fall just as the boss takes off, which play never does (`$57DA8`). Its setup no longer does that.
- **Line coverage** was checked with a throwaway build: the master runs and tests run every line of the game's C, 17,337 of them. That covers what the tool can't see: a routine that only a table leads to.
- **Names:** the new ones went straight into `re/symbols.txt`; `mise run import` brings them into Ghidra.
- Not run here: CI on Linux and Windows.

**2026-12-27, decided:** milestone 1 leaves out episode 2 and the test mode, so tickets 25 and 09 don't block this one any more.

- **A fourth list, left out**, has what they still run on the original: 8 calls, marked `left out:` in the C, and 15 blocks, marked so in `re/dead.txt`. Lists 1 and 2 are empty, and `mise run coverage` passes. It fails on a call or a block that isn't marked.
- **Episode 1 had one way into the left-out code**, which `episode1` never took. Kinds `$308` and `$309`, in rounds 12, 22 and 31, go to `$158B0` when they shoot. It's a bare `rts`, so the hybrid was right, but a release build would have had nothing to call. The C now treats it and `$158B2` as it does the other bare `rts`, and `diff_enemies` fails if the port calls one. It let them through before.
- **Checked against the ROM's tables:** every other animation routine and shot that episode 1's enemies can have is in C, for all the records of rounds 1 to 31, the late enemies and the turned ones.
