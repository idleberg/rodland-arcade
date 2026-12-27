# 12: Slicing milestone 1

Type: wayfinder:grilling
Status: done
Assignee: Jan (grilling)
Blocked by: 07 (Which video features the game uses), 09 (DIP switches and test mode), 10 (The sound CPU's time model and sound parity), 11 (The shell)

## Question

What are milestone 1's feature tickets, in the order the master runs reach the code?

- The slices after the first feature ticket (`docs/tickets/milestone-1-build/01-parity-pipeline-and-cycle-model.md`): boot, attract, round 1 onward, test mode, the sound program, the video model, and the shell. Each is sized to one agent session.
- Which master run each slice needs, and when the developer records it.
- Where differential tests stand in for master runs (leaf routines, rare DIP paths).
- What "feature-complete" is checked against: the list of routines and code paths, and how coverage is measured.

## Comments

**2026-12-18, resolution:** milestone 1 is 27 more feature tickets, 02–28 in `docs/tickets/milestone-1-build/`, written now in one numbered list. Their `Blocked by:` lines carry the order and what can run in parallel. 02 is ready for an agent, the recordings 04–08 are ready for a human, and the rest wait for triage. "C frontier" is in `GLOSSARY.md`, and the runs are named for what they cover.

- **The slice unit.** A translation slice is "C-only through frame N of run X": Musashi runs none of the main program from power-on through frame N. `parity` reports that frame as the run's C frontier, and the sound program has its own. Within a slice, translation is top-down, and a translated caller calls its untranslated callees on Musashi.
- **Triage.** A `needs-triage` slice gets its N, where that isn't a run's last frame, when it comes up. If it's too big for one session, it's split there: the new parts take the next free numbers, and `Blocked by:` carries the order.
- **Every slice's bar.**
  - Its run's C frontier reaches N.
  - Parity passes on every captured run, with model misses under 1 in 10,000.
  - Every newly translated leaf has a differential test, as does every path no master run reaches.
  - `mise run test` passes.

  `mise run test` keeps only `attract`, and `mise run parity` with no run checks all the runs.
- **Differential tests** are required for leaves and for paths no run reaches: mid-run `DSW` changes, coinage ratios, the lives carry and Infinite, difficulty values, error paths. Other routines are checked by the master runs, in context. The Amiga port's test for every routine was rejected, because a test of a non-leaf would need the calls into Musashi inside the harness.
- **Six master runs**, recorded early in one batch so that translation never waits for play:
  - `attract`, which exists;
  - `smoke`: a coin, round 1 into round 2, game over. It finishes bootstrap 04;
  - `episode1` and `episode2`, each to its ending;
  - `freeplay`: free play, flipped, two players, one `DSW` word for three needs;
  - `testmode`.

  Continuing with a coin after a game over is plain play, so the endings get master runs rather than differential tests. MAME stays at 0.289 until milestone 1 is done, because a `.inp` replays only on the MAME that recorded it, and the `.inp` files are worth a backup.
- **The reference is compressed** (ticket 03): each frame XORed with the one before and deflated with miniz, still one stream per kind with every frame. Raw, the two episode runs would be about 80 GB, against ADR 0007's "a few GB". A window of frames would lose regression on the frames before it, and sampling every k-th frame would report a failure up to k frames after its cause. ADR 0007 is amended in ticket 03.
- **Feature-complete** (ticket 27) means three lists, for both programs:
  - **untranslated:** the calls from C into Musashi still left, which the release build can't link with;
  - **unverified:** blocks a `charge()` names that no master run or differential test ran;
  - **dead:** an allowlist, each entry with its reason.

  The first two must be empty. The charge generator can't list every reachable block, because it sweeps a given range and doesn't follow `jsr`, `jmp` or jump tables, so the untranslated list comes from the C side.
- **The other tracks** follow the pieces tickets 10 and 11 set aside. None of them waits on main translation:
  - the display model (12);
  - dev play with the shell core (13), zip reading (14), config and menu (15);
  - the sound side on Musashi (16), the sound program in two slices (17–18), chip audio (19), audio output (20).

  Release packaging comes last (28), once coverage is clean (27).

**2026-12-23, amended:** there are five master runs. `testmode` was dropped (milestone 1 build, ticket 08), and ticket 09 (Test mode), still deferred, is checked by differential tests alone.

**2026-12-27, amended:** milestone 1 leaves out episode 2 (ticket 25) and the test mode (ticket 09). `coverage` lists what's left of them on the original as **left out**, apart from the other three lists, so the untranslated list can be empty without them. The release build then needs a way to link with those calls still in the C (ticket 28).
