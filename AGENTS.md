## Agent skills

### Issue tracker

Tickets live as local markdown files under `docs/tickets/<feature>/`. See `docs/agents/issue-tracker.md`.

### Triage labels

Default labels (needs-triage, needs-info, ready-for-agent, ready-for-human, wontfix), recorded as a `Status:` line in each ticket file. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: root `GLOSSARY.md` + `docs/adr/`, created lazily. See `docs/agents/domain.md`.

## Conventions

These are easy to reverse, so they aren't ADRs. The hard-to-reverse decisions are in `docs/adr/`.

- **No Python.** Tools are C in the CMake build, or shell in `mise.toml` tasks. Scripts that run inside a host tool are in that tool's language: Java for Ghidra, Lua for MAME. Third-party dev tools that happen to be written in Python are fine.
- **mise runs everything, hk runs the git hooks.** Tool versions are pinned in `mise.toml`. Machine-local paths (`GHIDRA_HOME`, `JAVA_HOME`, the romset) go in the gitignored `mise.local.toml`.
- **Dependencies come through FetchContent.** Pin each one to an exact tag, or to a commit hash where there's no tag, with the archive's `URL_HASH`. Add one only when it's first needed.
- **Code ported from MAME gets its BSD-3 header**: the MAME source files, their copyright holders and `SPDX-License-Identifier: BSD-3-Clause`. Its holders go in `THIRD-PARTY-NOTICES.txt`, as does any dependency that release builds include (ADR 0010).
- **Names live in `re/symbols.txt`** (address, name, kind), and `re/symbols-sound.txt` for the sound program. They're the single source of truth and round-trip with Ghidra. Agents may rename in Ghidra through ReVa, but a rename counts only once it's exported back with `mise run symbols-export`.
- **A romset is accepted by each ROM file's SHA-1**, as MAME's `megasys1.cpp` lists them. Any dump with the same ROM contents works, whatever the files are named or however they're zipped.
- **Speak of the game's ROM, not where it comes from.** Docs say the port needs the ROM and stop there: no wording about obtaining it, and no collection, pack or folder names that hint at a source. "romset" is fine as a word and in identifiers. MAME is named as the reference tool, and its set names (`rodlanda`) name a ROM version, never something to get.
