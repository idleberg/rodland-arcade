# 06: zword trial

Status: done

**What to build:** A written verdict on whether zword (sai2fast/zword) is worth using alongside Ghidra + ReVa, based on a known 68000 binary rather than its README.

- Test it on rodland-port's unpacked Amiga main image, where `re/symbols.txt` already names hundreds of routines. That gives ground truth without this repo's romset.
- Check:
  - Does it load a raw 68000 image at a given base address?
  - How does its decompilation of five or six named routines (a mix of small leaf routines and larger ones) compare with Ghidra's?
  - Does its Ghidra-XML import take the existing names?
  - How usable is its MCP server from Claude Code?
- Run it from a scratch directory. Don't add it to either repo's toolchain during the trial.

**Blocked by:** None (can start immediately).

- [x] Comments below hold the verdict (adopt as a second opinion / drop), with the routines compared and one example where it beat or lost to Ghidra.
- [x] (n/a: dropped) If adopted: a follow-up ticket to pin it in `mise.toml` and register its MCP server.

## Comments

**2026-12-17, verdict:** drop for now. zword 0.2.3 (released 2026-12-16, its first 68000 milestone) loads the image, takes the names and serves them over MCP. But on hand-written 68000 its pseudocode is noisier than Ghidra's on every routine that calls anything. It also silently drops a hardware read that has a side effect, and this repo's I/O depends on those reads. Worth another look when its m68k support has volatile regions and a register calling convention for hand-written code (see the last point).

Setup: release `zword-v0.2.3-aarch64-apple-darwin.tar.gz` (SHA-256 checked against the release's `SHA256SUMS`), run from a scratch directory with its own `--store`. Nothing was added to either repo or to the Claude Code config. Ghidra's side came from rodland-port's existing `work/` project, opened `-readOnly` by a scratch script that wrote an XML export and the decompilations.

- **Raw 68000 image at a base: yes.** `zword firmware select out/main.bin --arch m68k --base 0x100 --entry 0x100` maps it in about 60 ms. From the reset entry alone it finds 3 functions, because discovery stops at Copylock's ciphertext, as Ghidra's does. It doesn't decode speculatively or follow jump tables, so the 261 `code` starts from `re/symbols.txt` have to be given with `define-function --from`.
- **Ghidra XML import: takes the names, but needs four workarounds.**
  1. The view reports image base 0, not $100. `--image-base 0x100` (the obvious value) shifts every name by -$100, so it needs `--image-base 0x0`.
  2. It calls the file `wrong_binary`: it compares the XML's recorded SHA-256 (main.bin's) with the view's ID instead of the parent's. So it needs `--allow-other-binary`.
  3. The 488 imported function starts go to `interop.function` and don't become functions. `decompile Yield` answers "function ownership unresolved" until the starts are also given with `define-function`.
  4. Names must be unique. The Ghidra project has `TileDraw` at $5DDA, $6100 and $BF5E (only $BF5E is in `symbols.txt`). The XML import stores $6100 and $BF5E as `TileDraw_2` and `TileDraw_3`, so the one name `symbols.txt` gives is not kept as written. `define-function` with names refused the whole batch over the clash. Addresses only worked.

  After that: 229 function names and 329 globals. Hardware registers appear in pseudocode as named externs (`INTENA`, `JOY1DAT`, `CIAA_PRA`, `LastKeyCode`). `callers` rows carry the imported names. Ghidra's own labels at the same address (227, e.g. `MainInit`) count as "alias" but still resolve. An indexed global (`KeyMatrix`, `$5A(a0,d0.w)`) stays a raw `0x1f4e2`, where Ghidra names it.
- **Routines compared** (Ghidra 12.2 with the project's analysis and names; zword `--abi none`, the right choice for hand-written code):

  | Routine | Size | Result |
  |---|---|---|
  | `Yield` | 4 insns, leaf | Both miss the stack switch (`movea.l $e(a5),sp`). zword at least shows `a5 = *a5`; Ghidra drops both. Tie, both wrong. |
  | `WaitTicks` | small loop, calls `Yield` | **Ghidra.** zword makes everything after a call unknown (`unknown_m68k_a6_5162 + 0x1408`) and shows the stack temporary; Ghidra assumes a6 survives and reads cleanly. |
  | `AllocMem` | list walk, calls `FreeMem` | **Ghidra.** Same post-call noise. zword's loop test reads `!(((v1 < v6) ^ 1) & ((v1 == v6) ^ 1))` for Ghidra's `size < need`. Both lose `FreeMem`'s register arguments. |
  | `FreeMem` | list walk, calls `MemMerge` twice | Ghidra, narrowly. zword's loop is tidier, but the tail after the calls is `unknown_*` again. |
  | `ReadJoysticks` | bit twiddling, leaf | Tie. Both correct. zword lists d1, d2, d3, a3, a4 as "may be a result" (noise here). |
  | `VblKeyCommands` | branchy, leaf | **zword.** Ghidra turns a6 offsets that happen to fall inside the image into fake globals: `(&DAT_0000351a)[unaff_A6]`, `PTR_DAT_000017e4`. zword writes `m68k_a6 + 0x351a`, which is honest (it duplicates the quit block where Ghidra uses a `goto`). |
  | `KeyboardInt` | interrupt handler, `rte` | **Ghidra.** See below. |

- **Where it lost:** `KeyboardInt` at `$B936` does `move.b ($d01,a0),d0`, which reads CIAA ICR to acknowledge the interrupt, and d0 is then restored by `movem`. zword treats it as a dead load and leaves it out. Ghidra keeps `uVar2 = CIAA_ICR;` because the import marks the CIA block volatile. zword has no volatile regions for raw images. This repo's Ghidra import marks the I/O and video registers volatile too, so the same loss would hit the arcade code's I/O reads. Every function above is also `partial`, and under `--abi none` every memory access is wrapped in `__byte_swap_lane_bits16_16` / `_32_32`. `--abi gcc` removes the wrappers but assumes C conventions and hides the register results that hand-written code uses.
- **Where it won:** `VblKeyCommands`, above. Its explicit note on values left in registers (`return v3; /* a0 = v3 … may be a result */`) is also more honest than Ghidra's guessed return types (`undefined8 KeyboardInt` returning `CONCAT44(in_D0,in_D1)`).
- **MCP from Claude Code: usable.** Driven over stdio (`zword-mcp --store … --tools compact`) without registering it. The default `compact` set is 22 tools and about 32 KB of descriptions; `core` is 36 tools and about 114 KB. `decompile` by name returned 2.8 KB, and `callers` of `Yield` returned 33 rows (10.7 KB) with names. A wrong argument name gets an error that lists the accepted ones. `zword-mcp setup --client claude-code --print` would write a project `.mcp.json` entry plus `~/zword/store` and `~/zword/samples`. The catch is a second store whose names don't round-trip with `re/symbols.txt` (annotations, not Ghidra renames), next to ReVa, which already does.
- **Revisit when** zword's 68000 support has (a) volatile or I/O regions for raw images, (b) a "preserves the registers it doesn't write" assumption, or a hand-written register convention, so that values survive `bsr` without C rules, and (c) jump tables. At that point, rerun the seven routines above.
