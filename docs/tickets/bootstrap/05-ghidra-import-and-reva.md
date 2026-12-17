# 05: Ghidra import and ReVa

Status: ready-for-agent

**What to build:** The decrypted main and sound programs open in a Ghidra project with the names from `re/symbols.txt` applied, the names round-trip back to that file, and an agent can query and rename in Ghidra through ReVa's MCP server.

- Copy rodland-port's `SymbolsImport.java` and `SymbolsExport.java` Ghidra scripts. Adapt them only as far as needed to hold two programs (main and sound), for example one symbols file per program or an address-space column.
- mise tasks:
  - `import`: headless, 68000 big-endian, the images from ticket 03 at their load addresses, symbols applied.
  - `symbols-export`: write the names back.
  - `ghidra`: open the project.
- Seed `re/symbols.txt` with the hardware: the vector table, the reset entry, and the I/O and video RAM regions from MAME's MS1-A memory map.
- ReVa (cyberkaida/reverse-engineering-assistant) is pinned in `mise.toml` through mise's pipx backend, and registered in the repo's MCP config for Claude Code. `GHIDRA_HOME` and `JAVA_HOME` come from `mise.local.toml`.

**Blocked by:** 03 (Load and verify the romset).

- [ ] `mise run import` builds the project from scratch, with the seeded names visible.
- [ ] A rename made in Ghidra appears in `re/symbols.txt` after `mise run symbols-export`, and survives a fresh `mise run import`.
- [ ] Through ReVa, an agent decompiles the reset target and renames one function, with no headless run in between.

## Comments
