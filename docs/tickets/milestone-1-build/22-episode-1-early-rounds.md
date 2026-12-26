# 22: Episode 1, early rounds

Status: done

**What to build:** What comes between the rounds runs in C: the story (`$4506`) and the scenes that every special round shares, from what brings one on (`$47E0`) through its loop (`$4E2C`) to its end (`$4E88`), for both episodes. What a special round has of its own is tickets 33 on. The endings stay on the original, for tickets 24 and 25.

N is 7043, the last frame before the first special round's own code runs. The rest of the early rounds is tickets 33–35.

**Blocked by:** 05 (Record episode1), 21 (Smoke).

- [x] `episode1`'s C frontier is at or past 7043.
- [x] `mise run parity` passes on every captured run, with model misses under 1 in 10,000 in each.
- [x] Every newly translated leaf has a differential test, and so does every path translated here that no master run reaches.
- [x] `mise run test` passes.

## Comments

**2026-12-26, triage:** split. `episode1` runs about 10,400 instructions that are still on the original, and 358 of them come before frame 7044. By where they first run:

| Frames | What | Instructions |
|---|---|---|
| 4991–7043 | the story after round 2, round 3, the special round's start | 358 |
| 7044–9945 | the first special round | 2,358 |
| 9946–23865 | rounds 4–11, with the EXTRA bonus | 1,321 |
| 23866–28035 | the second special round | 1,068 |
| 28036–59830 | rounds 12–31, with the third | 1,494 |
| 59831–77552 | the fourth, the ending, attract | 3,808 |

So the special rounds are most of what's left, and the early rounds end where the second one starts, at 23865. This ticket also has the parts of its routines that `episode1` doesn't reach, or only later: the other scenes of the story, episode 2's special rounds and the end of a special round.

**2026-12-26, implementation:** the scenes are in `src/session.c`, the story's in `src/attract.c`.

- **`episode1` runs in C to frame 7043.** `freeplay` goes from 4541 to 8894, and `episode2` from 5270 to 5705.
- **Model misses** are what they were: 0 (`attract`), 0 (`smoke`), 0 (`freeplay`), 4 (`episode1`) and 2 (`episode2`).
- **All nine special rounds share these scenes**, the last one (`$14`, after round 34) included.
- **The endings are handed back** at `$4572`, `$4650` or `$468A`, the first test that finds one. The hybrid traps `$4506` and `$47E0`, where they lead back.
- **`palette_blink_step` is whole now.** Only the special rounds' start and the EXTRA bonuses set it off.
- **An A2 the original never set:** in a special round, `strike_enemies` reads an enemy's place through the A2 those blinks left. The hybrid hands it over until ticket 34 translates that branch (`docs/research/frame-scheduling.md`).
- **Still on the original in a special round:** its step in place of the flowers, its collisions, and the objects no other round has had yet.
- **Line coverage** was checked with a throwaway build: the differential tests run every new line of `src/session.c` and of the story.
- The new names went straight into `re/symbols.txt`. `mise run import` brings them into Ghidra. It drops any name not yet exported.
- Not run here: CI on Linux and Windows.
