# Map: milestone 1

Label: wayfinder:map

## Destination

Milestone 1 is fully planned: every architectural decision is made (with an ADR where one is warranted), and the work is split into feature tickets, the first of them ready for an agent. Milestone 1 itself is an accurate, feature-complete port of the World version: every code path a player or operator can reach, sound included, reproducing the original's slowdown. It's verified by parity against master runs, by pixel-exact screenshots at selected frames, and by sound-CPU RAM parity.

## Notes

- Planning only: tickets here decide; translation happens in the feature tickets this map ends with.
- ADRs 0001–0007 hold. Divergence from the original (including removing the slowdown) comes only after parity, behind a flag.
- Copy and adapt the Amiga port's verification shapes and vocabulary (`../rodland-port`: master run, reference dump, parity, parity mask, frame, the oracle, ADR 0009's sync points). Copy code where it fits; don't share it as a library.
- Translation runs top-down along the master runs, from reset through boot, attract and round 1 onward, with differential tests for leaf routines.
- Master runs are plain play in MAME, no cheats, recorded by the developer and added as translation reaches further.
- Sound is translated like the main program and drives chip models; it's checked by sound-CPU RAM parity and by ear, not sample-exact.
- The shell: macOS, Windows and Linux; keyboard and gamepad; coin and start keys; DIP settings from a config file; fullscreen toggle.
- Wording: speak of the game's ROM without framing where it comes from (see bootstrap ticket 08).
- Consult the `domain-modeling` skill; settled terms go in `GLOSSARY.md`.
- Research findings go to `docs/research/<name>.md` (git here is read-only for agents; no research branches).

## Decisions so far

<!-- one line per closed ticket: [title](file): gist -->

- [How the main program schedules its frame](01-how-the-main-program-schedules-its-frame.md): logic runs in per-scene loops outside interrupts, ticking after `wait_vblank`. IRQ 2 does all the per-frame work. A tick that overruns takes two frames, and IRQ 2 lands mid-tick.
- [Sound chip cores](02-sound-chip-cores.md): ymfm (MAME's own core, C++ behind a C wrapper) for the YM2151, our own small C model for the OKI M6295s.
- [Hybrid dev build](03-hybrid-dev-build.md): build it. Musashi runs the untranslated routines over the port's `mem`, traps hand the translated ones to C, and IRQ 2 is taken by the hybrid onto the supervisor stack. The frontend is called at line 240. C needs cycle charges from the first routine, and the parity mask covers memory below each stack pointer.
- [The parity pipeline](04-the-parity-pipeline.md): `capture` converts MAME's `.inp` into the port's own committed input log. A frame is one pass of line 240 from power-on. MAME dumps just before IRQ 2, so parity compares at the port's line-240 call on settled frames only. The reference is flat per-run files (`ram.bin`, `snd.bin`, `trace.txt`, screenshots), with no tiers and no separate oracle (ADR 0007).
- [CPU cost model or model plus reference sync](05-cpu-cost-model-or-model-plus-reference-sync.md): the model plus sync. One clock, with MAME-matched charges per basic block in C and Musashi's timing corrected for the four instructions where it differs. `charge()` runs IRQ 2 at line 240 inside C, and the no-slowdown flag is read only there and in `wait_vblank`. In parity, the trace decides where each frame ends, and model misses are reported against a 1-in-10,000 bar (ADRs 0008 and 0009).

## Not yet specified

- **The video model's details:** which layer modes and tile sizes the game actually sets, the priority PROM, sprite flipping and colour banks, all within ADR 0004.
- **The sound program:** its structure, how it's driven from the main CPU's latch, and what sound parity compares. The tempo comes from polling the YM2151's timer flags, so the sound CPU needs a time model of its own. OKI status reads return 0, as in MAME.
- **DIP switches and test mode:** which settings change game logic, and how the test mode's screens are reached and checked.
- **The shell:** control mapping, the config file, packaging per platform, CI with and without the ROM.
- **Slicing milestone 1:** the feature tickets themselves, in the order the master runs reach the code. The first includes building ticket 04's pipeline: the `capture` extensions (input log with its read-tap check, `ram.bin`, `snd.bin`, `trace.txt`, screenshots) and the `parity` runner, plus ticket 05's model: `charge()`, Musashi's timing corrections with their tests, the block-charge generator, and sync with model-miss reporting in `parity`.

## Out of scope

- Removing the slowdown: the next milestone, as a flag over milestone 1's CPU-time model.
- The Japanese version: its code is shifted throughout and would need a second address set.
- Netplay, save states, widescreen and high-score persistence: post-parity enhancements.
