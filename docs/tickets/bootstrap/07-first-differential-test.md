# 07: First differential test

Status: ready-for-human

**What to build:** The per-routine test harness (ADR 0005) works end to end on one real routine. Musashi runs an original routine from the decrypted main program, the C translation runs on an identical copy of the memory, and the test compares the results.

- Musashi comes in through FetchContent, pinned like rodland-port's. It's linked into tests only, never into the port.
- The port's memory is flat arrays at the original addresses, with big-endian accessors and named address macros (ADR 0003). Only the regions the chosen routine touches are needed now.
- Choose a small leaf routine found through ReVa: a memory clear, a copy loop or a palette upload. Name it in `re/symbols.txt` and translate it to C.
- The harness compares the memory ranges the routine writes, plus the registers it returns, and prints the first differing address on failure.
- rodland-port's `tools/dis68k.c` can be copied as the `dis` task, if it helps to read the routine.

**Blocked by:** 03 (Load and verify the romset), 05 (Ghidra import and ReVa).

- [x] The differential test passes for the chosen routine.
- [x] Breaking the C translation on purpose makes the test fail at the right address.
- [ ] The test skips cleanly without a romset, and CI stays green.

## Comments

**2026-12-17, implementation:** The routine is `clear_sprites` at `$16ED2`, in `src/game.c`. It stamps the 16-byte `SPRITE_TEMPLATE` from ROM (`$16EFA`: zeros, with x and y at `$180`, off screen) over all 128 entries of `SPRITE_TABLE` at `$F8000`, the work-RAM sprite list that `$A70` copies out. It has 11 callers, no calls of its own, and it saves every register it uses.

- **Found with `mise run dis`, not ReVa.** ReVa needs the Ghidra GUI (ticket 05's open box). `tools/dis.c` is rodland-port's `dis68k` without the oracle's executed-PC marks, over the 20-bit address space.
- **Memory is one flat 1 MiB array**, `mem` in `src/mem.h`, with the program image at 0. That covers every region at once, so the next routines need no new arrays, only address macros.
- **`tests/test_diff.c` is the harness and the test.** Both copies start as the same noise with the program at 0, so a missed write shows. Musashi starts from the reset stack, with D0–A6 set to distinct values, and runs until the routine returns to a sentinel address. The test compares `SPRITE_TABLE`'s 0x800 bytes, then D0–A7. It returns 77 without `RODLAND_ROMSET`, which ctest counts as a skip.
- Checks: it fails against an empty stub at `$0F8000`. With the loop stopped one entry short it fails with `first difference at $0F87F0`. The suite passes with the romset, and without it `romset_data` and `diff` are skipped. Not yet checked on CI: the MSVC and GCC builds of Musashi and the harness are unverified.
- `-fno-common` is now in the global flags, as GCC and LLVM clang already default to. Without it, Apple's linker warned about the alignment of the 1 MiB `mem` and Musashi's jump table.
