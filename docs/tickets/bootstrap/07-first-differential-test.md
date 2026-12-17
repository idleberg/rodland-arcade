# 07: First differential test

Status: ready-for-agent

**What to build:** The per-routine test harness (ADR 0005) works end to end on one real routine. Musashi runs an original routine from the decrypted main program, the C translation runs on an identical copy of the memory, and the test compares the results.

- Musashi comes in through FetchContent, pinned like rodland-port's. It's linked into tests only, never into the port.
- The port's memory is flat arrays at the original addresses, with big-endian accessors and named address macros (ADR 0003). Only the regions the chosen routine touches are needed now.
- Choose a small leaf routine found through ReVa: a memory clear, a copy loop or a palette upload. Name it in `re/symbols.txt` and translate it to C.
- The harness compares the memory ranges the routine writes, plus the registers it returns, and prints the first differing address on failure.
- rodland-port's `tools/dis68k.c` can be copied as the `dis` task, if it helps to read the routine.

**Blocked by:** 03 (Load and verify the romset), 05 (Ghidra import and ReVa).

- [ ] The differential test passes for the chosen routine.
- [ ] Breaking the C translation on purpose makes the test fail at the right address.
- [ ] The test skips cleanly without a romset, and CI stays green.

## Comments
