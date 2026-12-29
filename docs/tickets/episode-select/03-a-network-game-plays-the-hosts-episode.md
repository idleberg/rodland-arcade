# 03: A network game plays the netplay host's episode

Status: ready-for-agent

**What to build:** A network game plays the episode that's set on the netplay host's machine. The joiner gets it when the two connect, together with the delay, and its own setting neither matters nor changes.

- **It's the same from the launch screen and from the command line.** `--host` takes the episode that was last set in the options.
- **Only 1 and 2 are taken.** An answer from the netplay host with anything else is ignored, like any other that isn't valid.
- **The handshake changes, so netplay's own version goes up by one.** A machine with an older build is turned away with the message there is for that, and so is this one by an older netplay host.
- This replaces ticket 02's rule that a network game always plays episode 1.

Left out: an episode setting on the form for hosting, and a flag for it on the command line.

**Blocked by:** 02 (Choose the episode in the launch screen's options).

- [ ] With the netplay host on 2 and the joiner on 1, both play episode 2, and the other way round, both play episode 1.
- [ ] The joiner's own setting is the same after the session, and its next local game plays that.
- [ ] It holds for a second session with another episode, without quitting the program.
- [ ] Two versions of netplay turn each other away, and the one that's turned away says why.
- [ ] The tests of the wire format have the episode in the netplay host's answer, and an invalid one connects nothing.
- [ ] The input log of a session in episode 2 names the episode through its DIP switches, and replays the same on both hosts.
- [ ] Parity is untouched: `mise run parity` reports what it did before.
- [ ] The README's part on netplay, the glossary (Netplay host) and ADR 0014 say that the netplay host's episode counts.
- [ ] `mise run test` passes.
- [ ] Played by hand: two machines with different settings, one session in each episode.
