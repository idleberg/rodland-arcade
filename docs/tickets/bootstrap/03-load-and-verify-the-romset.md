# 03: Load and verify the romset

Status: ready-for-agent

**What to build:** A `mise run extract` task turns the user's romset into the images every later step works from: the main program, the sound program, and the graphics, written to the gitignored `out/`. A romset that isn't Rod-Land is refused with a clear message.

- Each ROM file is accepted by its SHA-1, matched against the hashes MAME's `megasys1.cpp` lists for the Rod-Land sets. File names and zip layout don't matter. Start with a plain directory, and add zip reading (miniz, through FetchContent) only if the developer's set from ticket 02 is zipped.
- The even/odd program ROMs are interleaved into big-endian 68000 images.
- The main program is decrypted with the board's scheme for this set's key. MAME's driver has the reference algorithm. Before porting it, check the license in the source file's header, and say in the code where the algorithm came from.
- The scroll-layer and sprite graphics are unmangled (`rodland_gfx_unmangle` in MAME: a data-line swap followed by an address-line swap).
- The loader is a library the port uses too, and a small extract tool wraps it. The port must be able to read the romset at launch (ADR 0002).

**Blocked by:** 01 (Toolchain skeleton), 02 (Provide the romset).

- [ ] `mise run extract` writes the main, sound and graphics images for the set from ticket 02.
- [ ] A romset with one ROM changed (a flipped byte in a copy) is refused, and the message names the file.
- [ ] The decrypted main program's reset vectors point into the ROM, and disassembly at the reset target reads as sensible 68000 code.
- [ ] If a `rodlandjb` set is available, the decrypted retail code matches its plain code wherever the two share routines. Write the result in Comments.
- [ ] Tests that need the romset skip cleanly in CI (ADR 0002).

## Comments
