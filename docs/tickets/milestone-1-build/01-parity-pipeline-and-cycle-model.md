# 01: Parity pipeline and cycle model

Status: done

**What to build:** `clear_sprites` (`$16ED2`, already in C in `src/game.c`) runs translated inside the hybrid dev build, and a master run passes parity against MAME's reference from reset, with the original's slowdown reproduced. This is the frame that every later translation slots into. The design is settled in milestone 1's tickets 03, 04 and 05 and in ADRs 0007, 0008 and 0009. Read those first. Ticket 03's prototype is `tests/proto_hybrid.c` on branch `prototype/hybrid-dev-build`. Read it with `git show`, never check it out, and copy what fits. `docs/research/cpu-timing.md` lists the setup details the prototype got wrong.

- **`capture` extensions** (ticket 04, ADR 0007), in `tools/capture.lua` and the `capture` task:
  - The dump moves to line 240, before IRQ 2. Instead of one file per frame, the reference is a flat `work/ref/<run>/ram.bin`, with frame n at offset (n−1)·0x1E800 and the existing layout per frame.
  - `snd.bin`: the sound CPU's work RAM, every frame.
  - `trace.txt`: per frame, the PC and USP where IRQ 2 interrupted the main program, and the cycle and caller of the `wait_vblank` entry, or none.
  - The input log `tests/fixtures/<run>.log`: a header with the MAME version, the run and the `DSW` word, then `SYSTEM`, `P1` and `P2` raw for each frame. A read tap on `$80000–$80005` fails the capture if any read in frame n doesn't return line n's words.
  - `shot_<n>.png` at the log's hand-added `SHOT <n>` lines.
- **The hybrid in the main tree** (ADR 0009):
  - Musashi over `mem`, stepped one instruction at a time. Translated routines are trapped by address.
  - IRQ 1, 2 and 3 are taken by the hybrid onto the supervisor stack. Power-on is at line 240, and the DIPs come from the log.
  - The board stubs from ticket 03.
  - Musashi stays out of release: the release build is unchanged.
- **The cycle model** (ADR 0008):
  - One clock, and `charge(block_addr, cycles)`.
  - IRQ 2 is delivered from `charge()` at line 240. The no-slowdown flag is read only in `charge()` and the C `wait_vblank`, and stays off.
  - Musashi's cycle table is corrected at startup for the four instructions, with interrupt entry at 44 + 9.
  - A C tool in the CMake build generates per-block charges from the disassembly, using the same timing table. `clear_sprites` gets its charges from it.
  - The `sound_update` echo interface, answered by the stub.
- **`parity <log> <refdir>`** in `tools/`, never shipped:
  - It replays the log from reset and compares at each line-240 call on settled frames. It masks 512 bytes below each stack pointer.
  - It stops at the first difference and names the range from `re/symbols.txt`.
  - It syncs frame ends to `trace.txt` and reports model misses against the 1-in-10,000 bar.
  - It's skipped without the romset, and a `mise run parity` task wraps it.

**Blocked by:** None. The first run is attract with no input. That needs no recording, and `capture` runs it without a `.inp`. The first played master run follows once the developer records one (bootstrap 04's `record smoke`).

- [x] `mise run capture <run> <last>` writes `ram.bin`, `snd.bin`, `trace.txt` and the input log, and the read-tap check passes.
- [x] The hybrid with nothing trapped passes parity on that run from reset to its last frame.
- [x] With `clear_sprites` trapped to C, parity still passes. With its charges removed, parity fails or reports model misses.
- [x] A test per Musashi correction checks that the generator's count for that opcode equals the corrected Musashi's.
- [x] Over 8,000 attract frames, the model alone makes no misses, matching `docs/research/cpu-timing.md`.
- [x] `mise run test` passes, and parity is skipped cleanly without the romset.

## Comments

**2026-12-18, implementation:** the hybrid is `src/hybrid.c`, the cycle model `src/timing.c` with `charge()` in `src/game.c`, the generator `tools/charges.c` (`mise run charges <start> <end>`), parity `tools/parity.c` (`mise run parity [--untrapped] <run>`, and `mise run test` runs it on attract). The first run is `tests/fixtures/attract.log`, 8,000 frames with no input.

- Verified on attract, 8,000 frames: capture passes its read tap. Parity passes from reset to frame 8000 in all 7,442 settled frames, untrapped and with `clear_sprites` trapped, with 0 model misses, in about 2 s. With `clear_sprites`' charges removed, memory still matches and parity reports 12 model misses. A log with one P1 word changed at frame 3000 fails at frame 3001 on `WORK_RAM+$1`. `SHOT` lines were checked on a 100-frame run; the attract log has none.
- `trace.txt` gained a column: each frame's `$80008` reads, as runs `VVVV*count`. After the sound reset, MAME's echo handshake times out (frames 1727–1731 and 5469–5473 of attract), which the stub can't reproduce, so parity replays the reference's reads, and past them the stub echoes the last command. ADR 0007 and ticket 04 don't mention the column.
- Re-anchoring (ADR 0008): the clock snaps to the trace's IRQ 2 flag-write cycle in settled frames only. In an overrun frame, the PC and USP match inside a loop (boot's `fill_words`, `$866`/`$868`) fires on an earlier iteration than the reference's, and snapping there lost up to 256 cycles of the loop per frame, 10 misses over attract. A tick whose `wait_vblank` entry is more than 256 cycles off the trace's also counts as a miss. Over attract the offsets run from −64 to +129.
- Not built: the `sound_update` echo interface, ticket 05's "the sound side reports the main-CPU cycle the echo appears at". `sound_update` is still on Musashi, which polls `$80008` itself, so nothing would call it yet. It belongs with `sound_update`'s translation. There's no C `wait_vblank` yet either, so the no-slowdown flag is read only in `charge()`.
- Sprite RAM is dumped and compared at `$08E000`, where the game writes it. MAME's `$08C000` is a mirror of the same bytes, so bootstrap 04's note is out of date, and references captured before still compare.
- On macOS, Musashi is built with `_setjmp`: it calls `setjmp` on every `m68k_execute`, and macOS's saves the signal mask, which made parity take 17 s instead of 2.
- Not run here: clang-format and typos (mise couldn't install them offline; lines were wrapped to 100 columns by hand), and CI on Linux and Windows.
