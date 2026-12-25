# CPU timing: Musashi against MAME

Research for [ticket 05](../tickets/milestone-1/05-cpu-cost-model-or-model-plus-reference-sync.md): does Musashi's 68000 cycle timing reproduce MAME's slowdown pattern, and where does it differ?

## Sources

- **MAME 0.289**, `rodlanda`, default DIPs, no input, 8,000 frames of attract from power-on. A Lua script logged, per frame, the cycle IRQ 2 entered, the PC and USP it interrupted, and the cycle and caller of each `wait_vblank` entry, the same way as [frame-scheduling.md](frame-scheduling.md#appendix-how-the-mame-measurements-were-taken). A second script logged every `$80008` read (11,167 of them). For frames 2400–2419, MAME's debugger traced every instruction.
- **Musashi**, as the untrapped reference machine in ticket 03's prototype (`tests/proto_hybrid.c` on `prototype/hybrid-dev-build`), with a per-frame trace of the same events added in a scratch copy.
- The scripts and the scratch copy were throwaway and aren't committed.

## Summary

- **The prototype's sound stub breaks first.** Musashi and MAME part at frame 1727. MAME's handshake times out three times around frames 1726–1730, each timeout costing about 51,000 cycles, while the stub echoes at once. The same timeouts happen at 5469–5473. In the demos, MAME's new sound commands also wait 14–91 tries (1,400–9,300 cycles).
- **Musashi runs about 2,400 ppm slow.** With MAME's `$80008` reads replayed, the two part at frame 5687. The error grows with tick length: 0 under 20,000 cycles, +180 to +257 at 60,000–120,000, and +533 at 160,000–180,000.
- **Four instruction timings and the interrupt entry account for all of it.** With those corrected, all 7,935 frames from 66 to 8000 agree on every overrun.
- **The margins are thin.** MAME had under 50 cycles to spare in 1 of 7,442 ticks, under 200 in 6, and under 1,000 in 48.

## Setting up a like-for-like run

- **MAME powers on at line 240, not line 0.** Its frame notifier fires at t = n × 106,778, so frame n covers [n·P, (n+1)·P). The prototype powered on at line 0, which put it 9,338 cycles off. With the phase matched, IRQ 2's first write lands in frame 65 in both machines: at cycle 64,427 in MAME and 64,364 in Musashi, both interrupting PC `$412`.
- **MAME's default DIP word reads `$BFFF`,** with bit 14 clear (demo sounds). P1 at `$80002` reads `$00FF`. The prototype used `$FFFF`.
- **MAME takes IRQ 3 and IRQ 1 every frame,** at about cycles 15,887 and 48,357. Their handlers do nothing, but their entries and `rte`s cost cycles, so the model takes them too.
- **Where each machine stamps an event:** MAME at the write tap, Musashi at the end of the writing instruction.

## Agreement (frames 66–8000)

| Musashi reference | Overruns agree / disagree | First disagreement | `ATTRACT_TICKS` off |
| --- | --- | --- | --- |
| Prototype as-is (sound stub, IRQ 2 only) | 7,325 / 610 | 1727 | 1729 |
| + MAME's `$80008` reads replayed | 7,519 / 416 | 5854 | 5856 |
| + IRQ 1 and 3 (the faithful baseline) | 7,349 / 586 | 5687 | 5689 |
| + the four instruction fixes, flat 44-cycle IRQ entry | 7,814 / 121 | 6754 | 6756 |
| + the four fixes, IRQ entry 44 + 9 | **7,935 / 0** | none | never |
| + the four fixes, IRQ entry with the E-clock phase modelled | 7,814 / 121 | 6754 | 6756 |

The `wait_vblank` entry error (Musashi − MAME), in frames where both entered:

| Run | Median | p10 | p90 | Min | Max |
| --- | --- | --- | --- | --- | --- |
| Faithful baseline (66–5686) | +3 | −35 | +199 | −229 | +1,397 |
| Four fixes, entry 44 + 9 (66–8000) | −4 | −33 | +25 | −66 | +127 |

**Where IRQ 2 lands** in frames where both overran: with the fixes, the PC matches in 146 of 492, is within 16 bytes (1–3 instructions) in 345, and within 256 bytes in 1.

## Where the timings differ

With the interrupt handlers and the wait spin cut out, the instruction streams of frames 2400–2419 are identical: 121,873 instructions over 1.5 million cycles. Musashi comes out 4,064 cycles slow there (+2,700 ppm).

| Instruction | MAME | Musashi | Instances | Net (Musashi − MAME) |
| --- | --- | --- | --- | --- |
| `adda.w #imm,An` | 12 | 14 | 2,532 | +5,064 |
| `bclr`/`bset`/`bchg` with a bit number (Dn or #imm) below 16 | 2 fewer | always the maximum | | +658 |
| `adda.l Dn,An` | 8 | 6 | 400 | −800 |
| `andi.l #imm,Dn` | 16 | 14 | 240 | −480 |
| Autovectored interrupt entry | 44 + 6..15 | 44 | 60 | about −380 |

- **`adda.w #imm`:** Musashi's `m68kmake` adds 2 cycles for an immediate source to `adda`. That's right for `.l` and wrong for `.w`.
- **Interrupt entry:** MAME's extra cycles are 6 + ((5 − t) mod 10), where t is the absolute cycle of the instruction boundary. That fits E-clock synchronisation of the autovector acknowledge. MAME also sometimes passes over the first instruction boundary after the IRQ line rises, when it falls within about 9 cycles of the line. Musashi takes the first boundary. The E-clock rule alone, without that late recognition, drifts and fails at 6754. A flat 44 + 9 passes all 8,000 frames, and that is partly luck, given the margins.
- **Ruled out:**
  - The IRQ 2 handler's body is the same on both machines: 3,584 cycles.
  - `DIVU`/`DIVS`: Musashi charges a flat 140/158, but there are only 53 divisions in 8,000 frames (850 cycles), and making them exact changed nothing.
  - `MULU` is already data-dependent in Musashi.
  - MAME's 120 kHz quantum showed no effect beyond the sound handshake.

## Open

- **MAME's late interrupt recognition and the E-clock phase aren't modelled.** A run whose margin falls inside them will show a model miss. In parity, sync covers it.
- **Only attract was measured instruction by instruction.** Rounds, and the instructions they use, haven't been. The master runs check them by tick length, which is how the fixes below were found.

## Later: the rest of the register-source family (2026-12-23)

The `episode2` run left the model from frame 65318 on: every tick came out 300–400 cycles short, and at 70387 one missed an overrun. The error followed the number of `add.l D6,D7`, at 2 cycles each. On a 68000, a long `add`, `sub`, `and` or `or` to a register takes 8 cycles from a register, where Musashi's table has 6. `adda.l Dn,An` above is one of that family, and the only one attract runs often enough to show.

- **Now 8 in `src/timing.c`:** `add.l` and `sub.l` from Dn or An, `adda.l` and `suba.l` from Dn or An, and `and.l` and `or.l` from Dn. `cmp.l` and `cmpa.l` stay at 6.
- **`suba.w #imm,An`** is 12, like `adda.w #imm,An`.
- The master runs back `add.l Dn,Dn`. The others are from the 68000 manual's timing tables, not measured against MAME.
- With them, all five master runs match to their last frame, with 0, 0, 1, 1 and 2 model misses (`attract`, `smoke`, `freeplay`, `episode1`, `episode2`).
- **Not corrected:** `addq.w #imm,An`, where Musashi has 4 and other tables 8. No run points at it.

## Later: the clock at the start of a tick (2026-12-24)

Lining up main's `$84308` writes with MAME's showed that sync re-anchored the clock 8 to 70 cycles early in settled frames. The error was the same every time for a given pair of places in `wait_vblank`'s spin: where IRQ 2 interrupted the original, and which block the C was in.

- **What's left of the spin** depends on that place: 68 cycles from `$724`, 48 from `$72C`, 40 from `$72E` and 78 from `$734`, where the flag was already tested. C goes on from the end of the block it charged: 38 from `$724` and 14 from `$72E`. Sync now adds the difference.
- **MAME stamps IRQ 2's flag write 8 cycles before its instruction ends.** The skew was 2, a median over the spin's cases.
- With both, main's `$84308` writes in attract land on MAME's cycle 79% of the time, and all but 9 of the rest within 6.
- **A tick that enters `wait_vblank` just before line 240 is in time.** C charges the `clr` with its block, so line 240 came at `$71E`, before the spin, and counted as a model miss. The early clock had hidden it.
- The model misses are now 0, 0, 0, 4 and 2 (`attract`, `smoke`, `freeplay`, `episode1`, `episode2`). In three of `episode1`'s, the port enters `wait_vblank` 1 to 17 cycles after line 240, where MAME takes IRQ 2 in the spin.

## Later: `muls` (2026-12-25)

A 68000's `muls` takes 38 cycles and 2 for each change of bit in its source, read with a 0 below its lowest bit. Musashi leaves out the last change of a positive source, the one from its top set bit to the 0 above it, and so comes out 2 short.

- **Measured** in MAME 0.289, with breakpoints around the three `muls Dn,Dn` in the players' code, over attract:

  | Source | MAME |
  | --- | --- |
  | 0 | 38 |
  | 1 to 4, 6 to 8 | 42 |
  | 5, 9, 10 | 46 |

- **Now corrected in `src/timing.c`** for `muls Dn,Dn`: 2 more for a source above 0. Every other source mode stays as Musashi has it.
- **Not measured:** negative sources, which are left as Musashi has them.
- The model misses stay at 0, 0, 0, 4 and 2 (`attract`, `smoke`, `freeplay`, `episode1`, `episode2`).
