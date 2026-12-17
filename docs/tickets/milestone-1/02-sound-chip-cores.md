# 02: Sound chip cores

Type: wayfinder:research
Status: done
Assignee: research agent
Blocked by: None

## Question

Which YM2151 core should the port drive, and how much work is our own OKI M6295 model?

- YM2151 candidates (ymfm, Nuked-OPM, others): licence and whether it fits a public repo and a shipped binary, language and build (C or C++, header-only or not), whether it can be pinned through FetchContent with a tag or commit and `URL_HASH`, CPU cost, and how close its output is to MAME's.
- The OKI M6295: what the chip does (ADPCM decoding, voices, the bank switching the board adds), and whether a small own model is enough or a library is worth it.
- A recommendation for both.

## Comments

**2026-12-17, resolution:** ymfm for the YM2151, pinned to a commit with `URL_HASH`. Our own small C model for both OKI M6295s. Details, the board wiring and the pins are in `docs/research/sound-chip-cores.md`.

- **ymfm** (BSD-3) has been MAME's YM2151 core since 0.230, so it matches the reference runs' samples and timer behaviour. The cost is C++14 in the build: about 60 lines of wrapper with a C interface, built with `-fno-exceptions -fno-rtti`, and static `libstdc++` on Linux. It used about 0.8% of a core. Nuked-OPM (LGPL, C) is closer to the real chip but differs from MAME, cost about 12% of a core, and is still being fixed. MAME's old core is GPL and retired.
- **The tempo comes from polling the YM2151's timer flags**, not from its interrupt: Rod-Land's sound-CPU IRQ 4 handler just returns. The model has to run the timers in sound-CPU time.
- **OKI M6295:** two chips at 30,303 Hz, each with its own 256 KB sample region and no banking on this board. About 150–200 lines of our own C, following MAME's ~160-line model. MAME's driver returns 0 for OKI status reads on this game, so ours does too while sound-CPU parity is compared against MAME. The real status can come later, behind a flag.
- The repo has no licence yet. That decides which notices ship with the binaries (ticket 06).
