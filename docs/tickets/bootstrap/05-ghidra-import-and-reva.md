# 05: Ghidra import and ReVa

Status: ready-for-human

**What to build:** The decrypted main and sound programs open in a Ghidra project with the names from `re/symbols.txt` applied, the names round-trip back to that file, and an agent can query and rename in Ghidra through ReVa's MCP server.

- Copy rodland-port's `SymbolsImport.java` and `SymbolsExport.java` Ghidra scripts. Adapt them only as far as needed to hold two programs (main and sound), for example one symbols file per program or an address-space column.
- mise tasks:
  - `import`: headless, 68000 big-endian, the images from ticket 03 at their load addresses, symbols applied.
  - `symbols-export`: write the names back.
  - `ghidra`: open the project.
- Seed `re/symbols.txt` with the hardware: the vector table, the reset entry, and the I/O and video RAM regions from MAME's MS1-A memory map.
- ReVa (cyberkaida/reverse-engineering-assistant) is pinned in `mise.toml` through mise's pipx backend, and registered in the repo's MCP config for Claude Code. `GHIDRA_HOME` and `JAVA_HOME` come from `mise.local.toml`.

**Blocked by:** 03 (Load and verify the romset).

- [x] `mise run import` builds the project from scratch, with the seeded names visible.
- [x] A rename made in Ghidra appears in `re/symbols.txt` after `mise run symbols-export`, and survives a fresh `mise run import`.
- [ ] Through ReVa, an agent decompiles the reset target and renames one function, with no headless run in between.

## Comments

**2026-12-17, implementation:** `tools/SymbolsImport.java` and `tools/SymbolsExport.java` are rodland-port's scripts, with one symbols file per program: `re/symbols.txt` for `main.bin` and `re/symbols-sound.txt` for `sound.bin`. `mise run import`, `symbols-export`, `ghidra` and `reva` are in `mise.toml`. What's left is for a human: the third box needs the Ghidra GUI.

- **ReVa runs in Ghidra's GUI, not through pipx (changed from the spec, agreed during implementation).** The pipx package `reverse-engineering-assistant` (`mcp-reva`) always opens a throwaway project in a temp folder (`reva_cli/launcher.py`, `tempfile.mkdtemp`), and it has no tool to open an existing project. Renames made through it could never reach `re/`. So `.mcp.json` points at the ReVa plugin inside Ghidra (`http://localhost:8080/mcp/message`), and `mise run reva` installs the v7.3.2 extension for Ghidra 12.2, pinned by SHA-256, into the user's Ghidra settings. The plugin has to be switched on once by hand (README).
- The import rebuilds `work/ghidra/Rodland` from scratch: 68000 big-endian, both images at 0, about 45 s for both. Memory blocks come from MAME's `megasys1A_map` and `megasys1A_sound_map`. I/O and video registers are volatile and export as `reg`. Sprite RAM is `$08C000`, mirrored at `$08E000`, which is the copy Rod-Land uses. Sound RAM `$0E0000` is mirrored at `$0F0000`, where the sound CPU's stack starts. The 20-bit address mask's mirrors, such as `$FFFxxxxx`, aren't mapped.
- Seeded: the 68000 vector table (vectors become pointers), `reset` at `$400` for both CPUs, and the I/O, video register and RAM regions. Import then export reproduces both files byte for byte.
- Round-trip check: a headless script renamed the function at `$215E2` (the reset `JMP` target) to `cold_start`, with the same user-defined source type a GUI rename gets. `symbols-export` wrote it to `re/symbols.txt`, and a fresh import plus export kept it. The test name was then removed again.
- Third box, to do: run `mise run ghidra`, switch on the plugins, open `main.bin`, start Claude Code in the repo, and have it decompile `reset` and rename `FUN_000215e2` through ReVa.
