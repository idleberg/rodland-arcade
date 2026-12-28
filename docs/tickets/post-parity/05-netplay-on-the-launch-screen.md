# 05: NETPLAY on the launch screen

Status: done

**What to build:** The launch screen gets NETPLAY between PLAY and OPTIONS, so a game started from the Finder or the Explorer can host or join without a command line. The steps are the Amiga port's.

    NETPLAY            HOST A GAME        JOIN A GAME

    HOST A GAME        PORT  7777         HOST
    JOIN A GAME        DELAY <AUTO>       PORT 7777
                       START              START

- **DELAY** is AUTO, or 1 to 30 frames: left and right change it, and so does picking it.
- **START** does what `--host` or `--join` does, with the same defaults. The page that waits is ticket 03's.
- **HOST A GAME opens on START**, so two presses host with the defaults. JOIN A GAME opens on the address.
- **Typing:** a field takes typing, pasting (Cmd+V, Ctrl+V) and Backspace, and shows a cursor while it's picked. It only takes characters it can hold: digits for the port, and letters, digits and `.-:%` for the address. There's no moving the cursor inside a field. A long address shows its end.
- **Pasting into HOST** replaces what's there. `host:port` and `[ipv6]:port` fill both fields, and a bare IPv6 address stays whole. The splitting is the join code's own, not a second copy.
- **Mistakes:** START checks the fields first. An empty or malformed address, or a port outside 1 to 65535, shows why and starts nothing.
- **Failed connections** come back to the form with the reason on it and the fields as they were. A session that ends later goes to the launch screen's first list, as in ticket 03.
- **Hints** stand under the list: what the picked field holds, and the delay in milliseconds.

Two things in today's menu get in the way:

- **Z and Space pick a line.** In a field, Z has to type a Z and Space must not start anything. Return still picks.
- **The pages are a straight line**, each with one page before it. These ones branch, so Back needs to know where each came from.

Left out:

- Remembering the last address.
- Typing an address with a gamepad. Hosting works with a gamepad alone.
- Finding games on the local network.

**Blocked by:** 03 (Host and join a network game from the command line). It can be done before or after 04, but not at the same time: both change the menu's code.

- [x] Without any flags, one copy hosts and another joins `127.0.0.1`, and they play.
- [x] Hosting with another port and a set delay works, and joining it by pasting `127.0.0.1:<port>` and `[::1]:<port>`.
- [x] A bad address or port shows why and starts nothing.
- [x] Joining where nobody hosts, and hosting on a port that's taken, come back to the form with the reason and the fields kept.
- [x] Back works on every page, the waiting one included, and goes to the line it came from.
- [x] An address with a `z` in it can be typed.
- [x] HOST A GAME works from a gamepad alone, headless in `test_shell`.
- [x] Tests cover the field checks and the split: `host:port`, `[ipv6]:port`, `[ipv6]`, a bare IPv6 address, a name, an empty address, and ports 0 and 65536.
- [x] Nothing overlaps or runs off the picture, with the longest address and the longest reason.
- [x] The README's Netplay section starts with the launch screen, and still has the flags.
- [x] `mise run test` passes.

## Comments

**2026-12-29:** Built. The boxes are checked by the tests, on macOS only: nobody has typed an address by hand or played from the forms on two machines yet.

- `netplay_data`, two processes with the ROM, now starts its second session from the forms: a typed port and a set delay on one side, a pasted address on the other. It plays up to round 5, with 20% loss.
- A paste into PORT replaces what's there too. With `7777` already in it, adding to it is never what's meant.
- A paste that can't be right changes nothing and says why. Taking only the characters that fit would have made port 10000 of `host:100000`.
- HOST A GAME and JOIN A GAME share one port. The fields keep what's in them until the program ends.
- Looking up a name still blocks the window, as with `--join`. CONNECTING TO THE HOST is drawn before it.
