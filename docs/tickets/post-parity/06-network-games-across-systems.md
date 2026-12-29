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

## Comments

**2026-12-29, the replays on macOS and Linux, and a stand-in for Windows:** no difference anywhere, on `01d44ae`. The boxes stay open, as nothing has run on a real Windows machine or been built with MSVC, which the release uses.

| Build | Compiler | `episode1`, 77,553 frames | The tests with the ROM |
| --- | --- | --- | --- |
| macOS arm64 | Apple clang 21 | the reference | 46 of 46 |
| macOS x86-64, under Rosetta | Apple clang 21 | the same | not run |
| Linux arm64, in Docker | GCC 13.3 | the same | 46 of 46 |
| Linux x86-64, in Docker under Rosetta | GCC 13.3 | the same | 46 of 46 |
| Windows x86-64, under Wine 9 | MinGW GCC 13 | the same | `net` and three replays, see below |

- **The audio is the same too**, on every frame of all five.
- **With everything on that the played programs have:** the whole games `played` and `played2` (50,000 and 70,000 frames) are the same on macOS and Linux, both arm64.
- **The release build's host on the Windows build** is the same as its hybrid over `episode1`, `played` and `played2`.
- **Undefined behaviour:** clang's address and undefined behaviour sanitizers report nothing, in the hybrid over `episode1`, in the release build's host over `episode1` and `played2`, and in the `net` test. That speaks for MSVC too, but doesn't replace running its build.

**Still to do on Windows.** Start Git Bash from the "x64 Native Tools" prompt, so that CMake takes MSVC. These steps haven't been tried there:

```sh
export RODLAND_ROMSET=... # without it, the tests that need the ROM are skipped and it still says passed
mise run test
build/frames_hybrid.exe tests/fixtures/episode1.log > windows.txt
tr -d '\r' < windows.txt | cut -d' ' -f1-7 | sha256sum
```

The sum is of the clock and the two RAM hashes, and has to be `648f94ec753e08ae1fad3b1fb67e3f96b3893de9dadaad9884654a4c6192ff4a`, as on the five builds above. If it isn't, compare `windows.txt` with the same file from macOS: the first line that differs names the frame.

Then the game between macOS and Windows, by hand.
