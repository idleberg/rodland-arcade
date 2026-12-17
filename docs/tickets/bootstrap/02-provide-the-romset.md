# 02: Provide the romset

Status: done

**What to build:** The developer's machine has a MAME `rodland` romset (or one of its clones) where the tools can find it. Nothing else in the repo needs game bytes, so every ticket that does is blocked by this one.

- Put the set under the gitignored `rom/`, zipped or as a directory.
- Write the path in `mise.local.toml`, as an env var the tasks read (for example `RODLAND_ROMSET`).
- Note in this ticket's comments which set it is (`rodland`, `rodlanda`, `rodlandj`, `rodlandjb`), and whether a plain-code bootleg (`rodlandjb`) is also available for cross-checking decryption.

**Blocked by:** None (can start immediately).

- [x] `mise.local.toml` names the romset path, and the files are there.
- [x] The set's name is recorded below.

## Comments

**2026-12-17, romset:** The set is **`rodlanda`** (Rod-Land, World, set 2). `RODLAND_ROMSET` in `mise.local.toml` points to `rom/Rod-Land (World, set 1) (MAME)/`. That folder is a MAME split set: the parent `rodland` files sit at the top and each clone has a subfolder (`rodlanda`, `rodlandj`, `rodlandjb`, `rodlandjb2`, `rittam`). `rodlanda` is the rom1 and rom2 in `rodlanda/` plus every other file from the parent. Every file's SHA-1 matches `megasys1.cpp`. The plain-code bootlegs `rodlandjb` and `rodlandjb2` are both there.

Why `rodlanda`: a throwaway decrypt with MAME's `ms1_gatearray.cpp` bitswaps shows that `rodland` (key 3) and `rodlanda` (key 2) decrypt to byte-identical program images. The two World sets differ only in their encryption. `rodlandj` decrypted with key 2 matches `rodlandjb` byte for byte. So ticket 03 needs only key 2, and the bootleg proves that one key. Only the first 0x40000 bytes (rom1/rom2) are encrypted; rom3/rom4 are plain.

World and Japan differ throughout the program (about 176 KB of 384 KB). Most of that comes from code shifting by a few bytes near 0x2000. The data area at 0x40000 also differs. A byte diff can't show whether the change is only language. That will be clearer once there's a disassembly (ticket 05).
