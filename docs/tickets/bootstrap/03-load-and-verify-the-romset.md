# 03: Load and verify the romset

Status: done

**What to build:** A `mise run extract` task turns the user's romset into the images every later step works from: the main program, the sound program, and the graphics, written to the gitignored `out/`. A romset that isn't Rod-Land is refused with a clear message.

- Each ROM file is accepted by its SHA-1, matched against the hashes MAME's `megasys1.cpp` lists for the Rod-Land sets. File names and zip layout don't matter. Start with a plain directory, and add zip reading (miniz, through FetchContent) only if the developer's set from ticket 02 is zipped.
- The even/odd program ROMs are interleaved into big-endian 68000 images.
- The main program is decrypted with the board's scheme for this set's key. MAME's driver has the reference algorithm. Before porting it, check the license in the source file's header, and say in the code where the algorithm came from.
- The scroll-layer and sprite graphics are unmangled (`rodland_gfx_unmangle` in MAME: a data-line swap followed by an address-line swap).
- The loader is a library the port uses too, and a small extract tool wraps it. The port must be able to read the romset at launch (ADR 0002).

**Blocked by:** 01 (Toolchain skeleton), 02 (Provide the romset).

- [x] `mise run extract` writes the main, sound and graphics images for the set from ticket 02.
- [x] A romset with one ROM changed (a flipped byte in a copy) is refused, and the message names the file.
- [x] The decrypted main program's reset vectors point into the ROM, and disassembly at the reset target reads as sensible 68000 code.
- [x] If a `rodlandjb` set is available, the decrypted retail code matches its plain code wherever the two share routines. Write the result in Comments.
- [x] Tests that need the romset skip cleanly in CI (ADR 0002).

## Comments

**2026-12-17, implementation:** `src/romset.{h,c}` is the loader library and `tools/extract.c` wraps it. `mise run extract` writes `main`, `sound`, `scroll1`–`3`, `sprites`, `oki1`–`2` and `prom` as `.bin` files to `out/`. It walks the directory tree with SDL's glob, so MAME's split layout works as is. The set from ticket 02 is a directory, so there's no zip reading and no miniz. The loader accepts `rodlanda` (GS-88000 gate array) and the parent `rodland` (MAME's "unkarray"). Both decrypt to the same image, and `rodlanda` wins when both are present. Japan sets are refused. The decryption and unmangle are ported from MAME's `ms1_gatearray.cpp` and `megasys1.cpp`, both BSD-3-Clause, with the source and authors noted in `romset.c`.

- Reset vectors: SSP `$000FFFFE`, PC `$400`. At `$400` the code is `JMP $215E2`, and at `$215E2` it starts with `MOVE #$2700,SR` and then sets up registers. The IRQ vectors point at `JSR $390C; RTE` (where `$390C` is a bare `RTS`), at a handler that writes `$F0010`, and at a plain `RTE`. That matches MAME's note that only IRQ 2 does real work.
- Cross-check: the library's GS-88000 decrypt applied to `rodlandj` gives `rodlandjb`'s plain program byte for byte. Before decryption 192,920 of the 0x40000 encrypted bytes differ; after it, none do.
- Graphics: the unmangled `scroll1` and `sprites` are byte-identical to `rodlandjb2`'s unencrypted graphics ROMs, concatenated in MAME's load order.
- Tests: `romset` (SHA-1 vector, a directory with no Rod-Land ROMs) runs everywhere. `romset_data` (loads the set, checks the reset vector, then flips a byte in each of the 13 ROMs in turn and expects a refusal that names the file) exits 77 without `RODLAND_ROMSET`, and ctest reports it as skipped.
