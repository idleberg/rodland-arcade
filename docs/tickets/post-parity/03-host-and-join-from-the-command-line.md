# 03: Host and join a network game from the command line

Status: ready-for-human

**What to build:** Two people play one game over the network, each on their own machine, as in the Amiga port (`../rodland-amiga`, its ADR 0017). One starts the game with `--host`, the other with `--join <address>`.

    rodland --host [port] [--delay <frames>]
    rodland --join <address>[:port]

"Host" already means something else in `GLOSSARY.md`, so this ticket says netplay host. The glossary needs a term for it too.

**How it works**

- **Lockstep with a fixed delay:** both machines run the whole game and send only inputs. A machine sends its input for a frame a few frames ahead, and waits at a frame until the other's input for it is there. There's no rollback, no joining a game in progress and no resync: the game's position is on the native C stack, which can't be saved.
- **This is safe because the game is deterministic:** its random seed is in emulated RAM and its clock counts cycles. The release build and the hybrid already get the same memory from the same inputs.
- **It's all in the shell**, at the one place that reads the inputs each frame. Parity has its own line-240 call, so it isn't touched (ADR 0001).
- **Both machines power on together**, with cleared RAM. A reset isn't enough, since it keeps RAM.

**Who plays whom**

- The netplay host is player 1 and the joiner is player 2.
- Every keyboard and gamepad on a machine drives that machine's player. There's no START: button 1 starts, joins and continues ([ticket 08](08-button-1-starts-the-game.md)). Opposite directions are still neither, also when they come from two devices.

**Connection**

- **Start from the Amiga port's transport and its test** rather than writing them again. It's the same author's CC0 code: UDP over IPv4 and IPv6, port 7777, no new dependency. What changes:
  - An input is one byte, the six controls, with no key codes. Lockstep counts frames.
  - No high-score table is sent: both machines start from the ROM's, also since the port [keeps the player's](07-high-scores-that-last.md).
  - The joiner sends the build's name in place of the game data's hash: the version, and whether it's the dev build. Another one is turned away with the reason. Both World ROM sets decrypt to the same program, so the ROM isn't compared.
  - It has a magic number of its own, so the two ports don't answer each other.
  - A frame is 17.8 ms, not 20, so the delay from the ping comes out differently.
  - The check for Apple's AWDL interface goes. The README covers it.
- **The delay:** the netplay host measures the ping for 2 seconds and picks it, or `--delay` sets it, from 1 to 30 frames. It stays fixed for the session, and both machines log it.
- **`RODLAND_NET_DROP=<percent>`** drops that share of outgoing packets, for testing.

**What the player sees**

- **Waiting** is a page of the launch screen: WAITING FOR A PLAYER, or CONNECTING TO THE HOST. Back cancels it. The flags skip the launch screen's first list.
- **A stall**, while the other machine's input is late, keeps the last picture. The window still answers, and the sound comes back by itself.
- **Nothing pauses the game or resets it:** Escape, Guide, F3 and losing focus do nothing during it. Closing the window leaves. Ticket 04 adds a menu.
- **Every ending goes to the launch screen, with the reason on it:** the other player left, nothing was heard for 5 seconds, a rejected build, an address that can't be found, a port that's taken, no answer, or a desync. PLAY then starts a local game as usual. A machine that leaves says so, so the other one stops at once.

**When the two games drift apart**

- Every 50 frames, both compare a hash of work RAM from `$0F0000` to `$0F7E00`. A difference ends the session and names the frame. The end of work RAM is left out because the hybrid's dead stack holds registers from whatever ran before.
- Each session's inputs are saved as an input log (ADR 0007), `net-host.log` or `net-join.log`, in the settings folder. The release test's programs can replay them, and comparing the two shows where they parted.

**Packaging and docs**

- Windows needs Winsock (`ws2_32`). The macOS app needs a local network usage description, because macOS 15 and later ask before an app reaches the local network.
- ADR 0014: netplay is delay-based lockstep, and why there's no rollback.
- `GLOSSARY.md`: the netplay host, Delay and Stall.
- The README gets a Netplay section: the flags, the port, forwarding or a VPN over IPv4, the firewall over IPv6, and the stutter that AirDrop's radio causes on Wi-Fi between Macs.

Left out:

- NAT traversal, and keeping the two clocks in step: a machine that runs a little fast just stalls now and then.
- Dragging the window: where that stops the game, it stalls the other player, and past 5 seconds it ends the session.
- Settings that change the game. A difficulty setting would have to come from the netplay host when a game starts. The slowdown fix ([ticket 01](01-slowdown-and-pacing.md)) isn't a setting but part of the build, and the version says so where it's left out.

**Blocked by:** 02 (A launch screen before the game), where a session waits and ends.

- [x] Two copies on one machine, `--host` and `--join 127.0.0.1`, play a two-player game through a round, and the two saved logs have the same inputs.
- [x] The same with `RODLAND_NET_DROP=20` on both.
- [x] Killing one ends the other within about 5 seconds. Closing its window ends the other at once.
- [x] A joiner with another version, and a dev build joining a release build, are turned away with the reason.
- [x] A byte of work RAM changed on one side, as a temporary edit, ends the session as a desync within 50 frames.
- [x] After a session, PLAY and a second network game both work without restarting the program.
- [ ] The transport's test covers the wire format, the delay's formula, lost packets and every ending. It runs in CI on all three systems, without the ROM.
- [x] `test_shell` plays a network game headless against a peer in the same process: both players' inputs land in the right ports, a late input stalls the game and the events still run, and Escape, F3 and losing focus do nothing.
- [x] A local game plays as before, and parity is untouched.
- [x] The ADR, the glossary and the README are updated.
- [x] `mise run test` passes.

## Comments

**2026-12-29:** Built. What's left is the CI box: the transport's test (`net`) is in `ctest`, so CI runs it at the next push. It has only passed on macOS so far, and `net.c` hasn't been compiled for Windows or Linux yet.

How the rest was checked:

- `netplay_data`, new, has two processes play each other with the ROM: a session that ends as a desync, a local game on each, then a second session with 20% loss on both, up to round 5. The two logs have the same inputs. The same without loss was a one-off. Both press random buttons, so nobody has played it by hand yet, nor between two machines.
- With the real program: killing the joiner ended the netplay host's game after 5.0 seconds, closing its window at once, and version 1.1 and the dev build were turned away with the reason.
- A network game ran at 56.19 frames a second, like a local one.
- Until ticket 05, a second network game can only be started by the code, so only the test does it.

To try between two machines: hosting over IPv6. The netplay host may answer from another of its addresses than the one the joiner typed, and then the joiner gets no answer (`src/net.h`).
