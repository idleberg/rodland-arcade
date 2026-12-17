# 02: Provide the romset

Status: ready-for-human

**What to build:** The developer's machine has a MAME `rodland` romset (or one of its clones) where the tools can find it. Nothing else in the repo needs game bytes, so every ticket that does is blocked by this one.

- Put the set under the gitignored `rom/`, zipped or as a directory.
- Write the path in `mise.local.toml`, as an env var the tasks read (for example `RODLAND_ROMSET`).
- Note in this ticket's comments which set it is (`rodland`, `rodlanda`, `rodlandj`, `rodlandjb`), and whether a plain-code bootleg (`rodlandjb`) is also available for cross-checking decryption.

**Blocked by:** None (can start immediately).

- [ ] `mise.local.toml` names the romset path, and the files are there.
- [ ] The set's name is recorded below.

## Comments
