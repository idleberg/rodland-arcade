# 06: The repo's licence

Type: wayfinder:grilling
Status: done
Assignee: Jan (grilling)
Blocked by: None

## Question

Which licence does the repo take, and what notices do the shipped binaries carry? Milestone 1 ships binaries with SDL3 (zlib) and ymfm (BSD-3), and possibly other third-party code. Musashi (MIT) ships only in tests. Does the Amiga port's choice carry over?

## Comments

**2026-12-17, resolution:** CC0 1.0, as in the Amiga port, recorded in ADR 0010.

- The licence covers only the repo's own work. `LICENSE.md` and the README say that Rod-Land and its program are Jaleco's.
- Code ported from MAME stays BSD-3-Clause. Each file says so in a header naming the MAME sources and holders, with `SPDX-License-Identifier: BSD-3-Clause`. Mixed files aren't split; the header names the MAME part (`src/romset.c` now).
- Release packages carry `THIRD-PARTY-NOTICES.txt` next to the executable. It's committed and kept by hand, and holds the BSD-3 notices for MAME's code and ymfm, and SDL's zlib licence. Each entry lands with its code, so ymfm's comes when ymfm is first fetched. There's no in-binary notice. Musashi never ships, so it has no entry. Where the file goes in each package is ticket 11's.
- `AGENTS.md` has the convention for code ported from MAME.
