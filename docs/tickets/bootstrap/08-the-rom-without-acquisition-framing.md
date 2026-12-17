# 08: The ROM without acquisition framing

Status: done

**What to build:** Nothing in the repo frames where the game data comes from or how to get it. The docs say the port needs the game's ROM and stop there: no "download", no collection or pack names, no folder names that hint at a source. "romset" as a word and in identifiers is fine. MAME stays named as the reference tool, and its set name stays only where a `mise` task needs it to start MAME.

- The README's game-data line says the port needs the ROM, without calling it a MAME set to obtain.
- Ticket 02's comment no longer names the folder the set sits in. The facts later tickets rely on (which encryption key, which program image, the plain-code cross-check) stay.
- `AGENTS.md` conventions gain the rule, so later tickets and agents follow it.

**Blocked by:** None (can start immediately).

- [x] A search of the versioned files finds no wording about obtaining the ROM and no collection or folder names.
- [x] `AGENTS.md` states the rule.

## Comments

**2026-12-17, implementation:** The README says the port needs the game's ROM. Ticket 02's comment says only that the set is in a folder under `rom/`. It keeps the split layout, because the `mame-roms` task depends on it. `AGENTS.md` has the rule. A search for "download", "obtain", "acquire" and the old folder name now finds only the download URLs for hk and ReVa, apart from the rule's own text here and in `AGENTS.md`.
