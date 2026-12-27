# 06: Network games across macOS, Windows and Linux

Status: ready-for-human

**What to build:** Evidence that builds for different systems play the same game. Netplay depends on it, and CI can't show it, because it has no ROM (ADR 0002). The builds come from three compilers, so undefined behaviour that one of them treats differently would show up here first.

- **The cheap check first:** on each system, replay the same input log and compare what it prints for every frame. `frames_hybrid tests/fixtures/episode1.log` prints the clock and a hash of main's RAM, the sound program's RAM and the audio. `mise run test` with the ROM then holds the release build on that system to it.
- **What counts:** the clock and the two RAM hashes have to match. The audio is floating point and isn't fed back to the game, so a difference there alone doesn't break netplay, but note it.
- **Then a real game**, between macOS and Windows, and with Linux if there's one at hand. Both need the same version. The release workflow, run by hand, gives the builds.

If the replays differ, the first line that does names the frame. File what's found as a ticket of its own.

**Blocked by:** 03 (Host and join a network game from the command line). The replays don't need it and can be done now.

- [ ] The replay's clock and RAM hashes are the same on macOS, Windows and Linux, on every frame of `episode1`.
- [ ] `mise run test` passes with the ROM on Windows and Linux.
- [ ] A network game between macOS and Windows goes through several rounds and a special round without a desync, and the two saved logs have the same inputs.
- [ ] The delay, the ping and how it felt are noted here, on a local network and, if possible, over the internet.
