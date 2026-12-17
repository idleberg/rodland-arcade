# 06: zword trial

Status: ready-for-agent

**What to build:** A written verdict on whether zword (sai2fast/zword) is worth using alongside Ghidra + ReVa, based on a known 68000 binary rather than its README.

- Test it on rodland-port's unpacked Amiga main image, where `re/symbols.txt` already names hundreds of routines. That gives ground truth without this repo's romset.
- Check:
  - Does it load a raw 68000 image at a given base address?
  - How does its decompilation of five or six named routines (a mix of small leaf routines and larger ones) compare with Ghidra's?
  - Does its Ghidra-XML import take the existing names?
  - How usable is its MCP server from Claude Code?
- Run it from a scratch directory. Don't add it to either repo's toolchain during the trial.

**Blocked by:** None (can start immediately).

- [ ] Comments below hold the verdict (adopt as a second opinion / drop), with the routines compared and one example where it beat or lost to Ghidra.
- [ ] If adopted: a follow-up ticket to pin it in `mise.toml` and register its MCP server.

## Comments
