# 03: A network game plays the netplay host's episode

Status: ready-for-human

**What to build:** A network game plays the episode that's set on the netplay host's machine. The joiner gets it when the two connect, together with the delay, and its own setting neither matters nor changes.

- **It's the same from the launch screen and from the command line.** `--host` takes the episode that was last set in the options.
- **Only 1 and 2 are taken.** An answer from the netplay host with anything else is ignored, like any other that isn't valid.
- **The handshake changes, so netplay's own version goes up by one.** A machine with an older build is turned away with the message there is for that, and so is this one by an older netplay host.
- This replaces ticket 02's rule that a network game always plays episode 1.

Left out: an episode setting on the form for hosting, and a flag for it on the command line.

**Blocked by:** 02 (Choose the episode in the launch screen's options).

- [x] With the netplay host on 2 and the joiner on 1, both play episode 2, and the other way round, both play episode 1.
- [x] The joiner's own setting is the same after the session, and its next local game plays that.
- [x] It holds for a second session with another episode, without quitting the program.
- [x] Two versions of netplay turn each other away, and the one that's turned away says why.
- [x] The tests of the wire format have the episode in the netplay host's answer, and an invalid one connects nothing.
- [x] The input log of a session in episode 2 names the episode through its DIP switches, and replays the same on both hosts.
- [x] Parity is untouched: `mise run parity` reports what it did before.
- [x] The README's part on netplay, the glossary (Netplay host) and ADR 0014 say that the netplay host's episode counts.
- [x] `mise run test` passes.
- [ ] Played by hand: two machines with different settings, one session in each episode.

## Comments

**2026-12-29, implementation:** the hand test is still open.

- **The episode is one more byte in READY**, after the delay, and netplay's version is 2. `net_episode` gives it on both machines, and `shell_launch` makes the DIP word from it.
- **`netplay_data` plays a session in each episode**, without quitting the program: the first with the netplay host on 1 and the joiner on 2, then both change their option for the second. The log of that one, in episode 2, is what `release_netplay` replays on both hosts.
- **Two versions were also tried for real:** the transport from before the change (version 1) and this one, each as the netplay host of the other. The joiner is turned away both times and says why.
- **Parity's program** is the same file, byte for byte, as before the change. All five runs pass.
