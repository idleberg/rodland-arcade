# 02: Boot

Status: ready-for-human

**What to build:** The main program runs in C from power-on until `attract_loop` (`$23EC`) first runs, on `attract`. It's the first translation slice. It also builds the two things every later slice uses: calls from C into routines still on Musashi, and the C frontier in `parity`. Read ticket 01 and its comments, ADR 0009, and milestone 1's ticket 12 (how slices work) first.

- **Calls from C into Musashi.** Translation is top-down: a translated caller calls its untranslated callees on Musashi. Ticket 03's prototype pushed a sentinel return address, set the PC and stepped until it came back (`tests/proto_hybrid.c` on branch `prototype/hybrid-dev-build`; read it with `git show`, never check it out). `at_block` in `src/hybrid.c` already does this for interrupt handlers. Make it a host hook in `game.h` beside `at_block`, so the `game` library still doesn't link Musashi. Its call sites are what's left to translate, and the release build can't link while any remain.
- **The C frontier** (`GLOSSARY.md`). `parity` prints each run's: the last frame through which Musashi ran none of the main program, interrupt handlers included. `mise run parity` with no run checks every run in `tests/fixtures/`.
- **Boot, top-down.** Reset (`$400`), `power_on_test` (`$215E2`), the switch to user mode (`$406`) and `main` (`$22FA`) up to its first call to `attract_loop`, with every interrupt-handler path those frames reach. IRQ 2 comes from frame 65 on (`docs/research/frame-scheduling.md`). This slice's N is the frame `attract_loop` first runs: measure it. If that's more than one session, cut N earlier and put the rest in a new ticket that blocks 10.
- **Differential tests** (ADR 0005, `tests/test_diff.c`) for every newly translated leaf. From ticket 09, also for the settings boot reads, wherever this slice translates the routine: difficulty with the SW2 1–2 carry, flip (`main` `$23BC`), the coinage tables and free play in `coinage_read`, and the service switch's freeze in `wait_vblank`. `ram_error`, the RAM test's failure path, is a path no run reaches.
- Charges come from `tools/charges.c`. New names go in `re/symbols.txt`.

**Blocked by:** None.

- [x] A translated routine calls an untranslated one through the hook, and parity passes.
- [x] `parity` prints each run's C frontier, and `mise run parity` with no run checks them all.
- [x] `attract`'s C frontier is at or past the frame `attract_loop` first runs, or the N this ticket was cut to.
- [x] Parity passes on `attract`, with model misses under 1 in 10,000.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-19, implementation:** boot is C in `src/boot.c`, from reset to `attract_loop`'s first wait. The interrupt handlers, the wait and what vblank calls are in `src/vblank.c`, and the leaves are in `src/game.c`. The hybrid takes over at `$23F2`.

- The hooks in `game.h`:
  - `call_original` calls into the original, which returns to a sentinel.
  - `jump_original` hands over with D0–A6 and doesn't return.
  - `user_mode`.

  `src/hybrid.c` implements them on Musashi. The palette jobs' on-paths go through `call_original`, and so do `bookkeeping_call`'s services other than 0 and 10. The on-paths ran 598 times over `attract`, with parity passing.
- `call_original` pushes a sentinel, not the real return address. That's fine unless a callee waits for a frame while its own frame is live.
- N is measured. IRQ 2 first runs in frame 65 and `attract_loop` in frame 72. `attract`'s C frontier is 72, and C hands over early in frame 73.
- The registers at the two hand-offs are boot constants, checked with a probe on the original. The hand-offs are `$23F2`, and `$2322` for the service switch.
- Parity now masks the user stack between the port's USP and the reference's. Everything there is dead, but frame 73 had a stale return address in it.
- Outside the ticket: the charge generator counted `ext.w`/`ext.l` as `movem`, which put `obj_ram_build` 15,840 cycles over. It's fixed in `src/timing.c`, with tests.
- When every run is skipped, `mise run parity` with no run exits 77, the same as a single skipped run.
- The release `rodland` doesn't link `game` yet. "Can't link while call sites remain" has nothing to check until it does.
- Box 5 is open. Two translated paths that no master run reaches have no differential test:
  - `read_system_inputs` when SYSTEM never settles.
  - `power_on_test`'s branches to `ram_error`. `ram_error` itself is tested, for all 4 tests in both layouts.

  Both need inputs or RAM that change under the test. The C reads flat `mem`, so testing them takes a read seam. Whether that's worth adding is your call.
- Not run here: clang-format and typos (mise couldn't install them offline, so the runs used `MISE_DISABLE_TOOLS=clang-format,hk,typos`), and CI on Linux and Windows.
