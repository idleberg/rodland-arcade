# No game bytes in the repo

The repo is public, so nothing taken byte for byte from the game is committed. That rules out the romset, single ROMs, decrypted or unmangled images, MAME recordings and dumps, the Ghidra database and converted assets. They live in the gitignored `rom/`, `out/` and `work/`. Only original work is versioned: tools, C source, and symbol names and notes as text (`re/symbols.txt`, `re/notes.md`). The port reads the user's romset at launch and decrypts it in memory.

Decryption tables and the gfx unmangle bit orders are not game bytes. They describe the board's custom chips, and they're committed as code.
