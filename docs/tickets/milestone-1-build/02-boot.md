# 02: Boot

Status: ready-for-agent

**What to build:** The main program runs in C from power-on until `attract_loop` (`$23EC`) first runs, on `attract`. It's the first translation slice. It also builds the two things every later slice uses: calls from C into routines still on Musashi, and the C frontier in `parity`. Read ticket 01 and its comments, ADR 0009, and milestone 1's ticket 12 (how slices work) first.

- **Calls from C into Musashi.** Translation is top-down: a translated caller calls its untranslated callees on Musashi. Ticket 03's prototype pushed a sentinel return address, set the PC and stepped until it came back (`tests/proto_hybrid.c` on branch `prototype/hybrid-dev-build`; read it with `git show`, never check it out). `at_block` in `src/hybrid.c` already does this for interrupt handlers. Make it a host hook in `game.h` beside `at_block`, so the `game` library still doesn't link Musashi. Its call sites are what's left to translate, and the release build can't link while any remain.
- **The C frontier** (`GLOSSARY.md`). `parity` prints each run's: the last frame through which Musashi ran none of the main program, interrupt handlers included. `mise run parity` with no run checks every run in `tests/fixtures/`.
- **Boot, top-down.** Reset (`$400`), `power_on_test` (`$215E2`), the switch to user mode (`$406`) and `main` (`$22FA`) up to its first call to `attract_loop`, with every interrupt-handler path those frames reach. IRQ 2 comes from frame 65 on (`docs/research/frame-scheduling.md`). This slice's N is the frame `attract_loop` first runs: measure it. If that's more than one session, cut N earlier and put the rest in a new ticket that blocks 10.
- **Differential tests** (ADR 0005, `tests/test_diff.c`) for every newly translated leaf. From ticket 09, also for the settings boot reads, wherever this slice translates the routine: difficulty with the SW2 1–2 carry, flip (`main` `$23BC`), the coinage tables and free play in `coinage_read`, and the service switch's freeze in `wait_vblank`. `ram_error`, the RAM test's failure path, is a path no run reaches.
- Charges come from `tools/charges.c`. New names go in `re/symbols.txt`.

**Blocked by:** None.

- [ ] A translated routine calls an untranslated one through the hook, and parity passes.
- [ ] `parity` prints each run's C frontier, and `mise run parity` with no run checks them all.
- [ ] `attract`'s C frontier is at or past the frame `attract_loop` first runs, or the N this ticket was cut to.
- [ ] Parity passes on `attract`, with model misses under 1 in 10,000.
- [ ] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [ ] `mise run test` passes.
