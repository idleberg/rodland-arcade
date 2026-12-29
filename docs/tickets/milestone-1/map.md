# Map: milestone 1

Label: wayfinder:map

## Destination

Milestone 1 is fully planned: every architectural decision is made (with an ADR where one is warranted), and the work is split into feature tickets, the first of them ready for an agent. Milestone 1 itself is an accurate, feature-complete port of the World version: every code path a player or operator can reach, but for the test mode (amended 2026-12-27 and 2026-12-29), sound included, reproducing the original's slowdown. It's verified by parity against master runs, by pixel-exact screenshots at selected frames, and by sound-CPU RAM parity.

## Notes

- Planning only: tickets here decide; translation happens in the feature tickets this map ends with.
- ADRs 0001–0007 hold. Divergence from the original (including removing the slowdown) comes only after parity, behind a flag.
- Copy and adapt the Amiga port's verification shapes and vocabulary (`../rodland-port`: master run, reference dump, parity, parity mask, frame, the oracle, ADR 0009's sync points). Copy code where it fits; don't share it as a library.
- Translation runs top-down along the master runs, from reset through boot, attract and round 1 onward, with differential tests for leaf routines.
- Master runs are plain play in MAME, no cheats, recorded by the developer. Continuing with a coin is plain play. All five are recorded early (ticket 12).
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
- [The repo's licence](06-the-repos-licence.md): CC0 1.0, covering only the repo's own work (ADR 0010). Code ported from MAME stays BSD-3 with a per-file header, and release packages carry a hand-kept `THIRD-PARTY-NOTICES.txt` for MAME, ymfm and SDL.
- [Which video features the game uses](07-which-video-features-the-game-uses.md): a small, fixed part of the MS1-A video. One priority order, layers 1 and 2 at 16×16 and layer 3 at 8×8 with only the page layout changing, sprites with colour and X flip through an OBJ RAM built once at boot, a 1,024-entry palette, and flip as a 180° rotation. The one special effect, the EXTRA bonus's sprite trails, is in the display model too, following MAME's code.
- [How the sound program is built](08-how-the-sound-program-is-built.md): a polling loop timed by YM2151 timer A, with no interrupts. Every 10,240 sound-CPU cycles (8,777 main-CPU cycles) it reads the latch, echoes it and runs one tick of six groups of 16 tracks. Long ticks (song starts, up to 303,000 cycles) lose timer periods, so the sound side needs instruction-level timing. After `sound_reset`, the first echo comes 6.41 frames later.
- [DIP switches and test mode](09-dip-switches-and-test-mode.md): every `DSW` bit matches MAME's except the difficulty labels and the "unused" SW2 1–2, which shift lives and difficulty through a carry. Most settings are read once, at boot or at a new game. Test mode is entered only by powering on with the service switch on, and left only by a reset. Master runs need free play and episode 2; differential tests cover the rest, test mode included (amended 2026-12-23).
- [The sound CPU's time model and sound parity](10-the-sound-cpus-time-model-and-sound-parity.md): the sound CPU gets ADR 0008's model on its own 7 MHz clock, on a second Musashi in the hybrid, with ymfm's timer and busy as deadlines on it. It runs behind main and is caught up at every latch access, reset write and line 240, so the echo is read through the bus. In parity, the trace feeds both sides of the handshake. Sound RAM is compared on settled sound frames, where the sound CPU waits in its timer poll, and the misses are reported against a 1-in-10,000 bar (ADR 0011). Audio output goes to ticket 11.
- [The shell](11-the-shell.md): SDL3 in C, with settings and remapping in a menu drawn in the game window (ADR 0012), with free play and fixed DIP switches in place of coins and switch settings (amended 2026-12-22). The game always runs at 56.19 Hz, paced by the audio device with VSync on (ADR 0013), and SDL mixes the chips' three streams. MAME's cabinet keys, player 1 on arrows with Z and X, gamepads by SDL's standard layout, a `key = value` config in SDL's preferences folder. The ROM comes from the command line, `RODLAND_ROMSET`, the config or a folder dialog, with zips read through miniz. A tag builds unsigned archives per platform, the first once the release build plays; nothing in CI runs with the ROM.
- [Slicing milestone 1](12-slicing-milestone-1.md): feature tickets 02–28 in `../milestone-1-build/`, with 02 (boot) ready for an agent. A translation slice is "C-only through frame N of a run", the run's C frontier, translated top-down, and it passes parity on every run. Five master runs (`attract`, `smoke`, `episode1`, `episode2`, `freeplay`; amended 2026-12-23) are recorded early, continuing with coins to both endings, and their reference is compressed. Differential tests cover leaves and paths no run reaches. Feature-complete means no calls from C into Musashi remain, every charged block was run by a master run or a differential test, and the dead blocks are listed with reasons.

## Not yet specified

Nothing: milestone 1's work is feature tickets 01–32 in `../milestone-1-build/`.

## Out of scope

- Episode 2 and the test mode (decided 2026-12-27). The test mode's ticket, 09 in `../milestone-1-build/`, stays deferred. Episode 2 was ported after all, in tickets 25 and 41 to 44 there (amended 2026-12-27), and is on in the release build too ([episode-select's ticket 01](../episode-select/01-the-release-build-plays-episode-2.md), amended 2026-12-29).
- Removing the slowdown: the next milestone, as a flag over milestone 1's CPU-time model.
- The Japanese version: its code is shifted throughout and would need a second address set.
- Save states, widescreen and high-score persistence: post-parity enhancements.

### Upcoming features

With tickets (added 2026-12-28), like the Amiga port's:

- **A launch screen** before the game boots: [post-parity 02](../post-parity/02-launch-screen.md). It comes before netplay after all, since a network game starts from it and ends on it.
- **Netplay**: post-parity [03](../post-parity/03-host-and-join-from-the-command-line.md), [04](../post-parity/04-the-menu-during-a-network-game.md), [05](../post-parity/05-netplay-on-the-launch-screen.md) and [06](../post-parity/06-network-games-across-systems.md). It doesn't wait for episode 2.
- **High scores that last** through a reset and between runs: [post-parity 07](../post-parity/07-high-scores-that-last.md).

Wanted, but with no tickets yet:

- **Difficulty** (Easy, Normal, Hard, Hardest) and **service mode**, which is the original's test mode, on the launch screen.
