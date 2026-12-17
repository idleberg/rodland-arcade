# Map: milestone 1

Label: wayfinder:map

## Destination

Milestone 1 is fully planned: every architectural decision is made (with an ADR where one is warranted), and the work is split into feature tickets, the first of them ready for an agent. Milestone 1 itself is an accurate, feature-complete port of the World version: every code path a player or operator can reach, sound included, reproducing the original's slowdown. It's verified by parity against master runs, by pixel-exact screenshots at selected frames, and by sound-CPU RAM parity.

## Notes

- Planning only: tickets here decide; translation happens in the feature tickets this map ends with.
- ADRs 0001–0006 hold. Divergence from the original (including removing the slowdown) comes only after parity, behind a flag.
- Copy and adapt the Amiga port's verification shapes and vocabulary (`../rodland-port`: master run, reference dump, parity, parity mask, frame, the oracle, ADR 0009's sync points). Copy code where it fits; don't share it as a library.
- Translation runs top-down along the master runs, from reset through boot, attract and round 1 onward, with differential tests for leaf routines.
- Master runs are plain play in MAME, no cheats, recorded by the developer and added as translation reaches further.
- Sound is translated like the main program and drives chip models; it's checked by sound-CPU RAM parity and by ear, not sample-exact.
- The shell: macOS, Windows and Linux; keyboard and gamepad; coin and start keys; DIP settings from a config file; fullscreen toggle.
- Wording: speak of the game's ROM without framing where it comes from (see bootstrap ticket 08).
- Consult the `domain-modeling` skill; there's no `GLOSSARY.md` yet, create it when the first term settles.
- Research findings go to `docs/research/<name>.md` (git here is read-only for agents; no research branches).

## Decisions so far

<!-- one line per closed ticket: [title](file): gist -->

## Not yet specified

- **The video model's details:** which layer modes and tile sizes the game actually sets, the priority PROM, sprite flipping and colour banks, all within ADR 0004.
- **The sound program:** its structure, how it's driven from the main CPU's latch, and what sound parity compares, once the chip cores are chosen.
- **DIP switches and test mode:** which settings change game logic, and how the test mode's screens are reached and checked.
- **The shell:** control mapping, the config file, packaging per platform, CI with and without the ROM.
- **Slicing milestone 1:** the feature tickets themselves, in the order the master runs reach the code.

## Out of scope

- Removing the slowdown: the next milestone, as a flag over milestone 1's CPU-time model.
- The Japanese version: its code is shifted throughout and would need a second address set.
- Netplay, save states, widescreen and high-score persistence: post-parity enhancements.
