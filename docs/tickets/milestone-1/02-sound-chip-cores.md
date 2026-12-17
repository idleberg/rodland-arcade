# 02: Sound chip cores

Type: wayfinder:research
Status: open
Assignee: research agent
Blocked by: None

## Question

Which YM2151 core should the port drive, and how much work is our own OKI M6295 model?

- YM2151 candidates (ymfm, Nuked-OPM, others): licence and whether it fits a public repo and a shipped binary, language and build (C or C++, header-only or not), whether it can be pinned through FetchContent with a tag or commit and `URL_HASH`, CPU cost, and how close its output is to MAME's.
- The OKI M6295: what the chip does (ADPCM decoding, voices, the bank switching the board adds), and whether a small own model is enough or a library is worth it.
- A recommendation for both.
