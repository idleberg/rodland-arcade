# Rod-Land

A native port of the arcade game *Rod-Land* (Jaleco, 1990) to macOS, Windows and Linux. The game code is translated to C, routine by routine, from the original 68000 program, and it runs on SDL3.

It plays both episodes through to their endings.

> [!NOTE]
> This is an unofficial fan project. It isn't affiliated with or endorsed by Jaleco or any other rights holder of *Rod-Land*, and it doesn't include any game data.

## Game data

The port needs the game's ROM, and reads all graphics, sound and levels from it. The files are only ever read, never changed. They're recognised by their contents, so their names don't matter, and they can be in subfolders or zips.

The port finds the ROM's folder in this order:

1. the path given on the command line
2. the path in the environment variable `RODLAND_ROMSET`
3. the path it remembered from the last time you picked one
4. a folder dialog that asks you for it

## Differences from the original

- **No slowdown.** The original drops to half speed when there's a lot on screen, mostly at the start of a round. The port keeps its full speed, which also makes those moments harder.
- **Shorter transitions.** Fades take half as long, and so do the scenes where nobody can play: the scroll into the next round, the pause after the last flower, and the end of a special round. Story pages and the other screens with something to read stay up as long as before, but button 1 also skips the picture of the EXTRA bonus, as it does a page of the story. The tank, a boss, also fades as slowly as it did, because it can't be hit meanwhile.
- **Steady enemies.** In the original, the round's clock changes how fast the enemies walk, climb and fall: they start slowly, and speed up and slow down from then on. In the port they have one speed from the start, close to the Amiga version's in the first rounds. Later rounds are still faster, and the bosses haven't changed.
- **The episode is an option.** The original starts with episode 1, and a code on the start screen chooses the other one. In the port you set it on the [launch screen](#launch-screen). The code does nothing, and the last picture of episode 1's ending doesn't show it.
- **No credits.** The game is on free play, and the CONTINUE screen doesn't count them.
- **High scores that last.** The original forgets them at every reset. The port [keeps them](#high-scores), also after you quit.

## Building

You need [mise](https://mise.jdx.dev) and a C and C++ compiler. mise provides CMake and Ninja, and SDL3 and the other libraries are downloaded during the build. On Linux, SDL3 also needs the development packages that [ci.yml](.github/workflows/ci.yml) installs.

```sh
mise run build      # builds build/Rod-Land.app on macOS, build/rodland elsewhere
mise run play       # builds and starts the game
mise run play-dev   # builds and starts the dev build
```

Three CMake options bring back the original's pace. Set them once, and then build as above:

```sh
mise exec -- cmake -B build -G Ninja -DRODLAND_NO_SLOWDOWN=OFF
```

- `RODLAND_NO_SLOWDOWN=OFF` slows down where the original does.
- `RODLAND_FAST_TRANSITION=OFF` runs the fades, and the scenes where nobody can play, at the original's speed, and button 1 doesn't skip the EXTRA bonus's picture.
- `RODLAND_STEADY_ENEMIES=OFF` has the enemies change speed with the round's clock.

A build with any of them off can play [network games](#netplay) only with one that has the same ones off.

The two builds play the same game. The dev build also runs the original's test mode, which isn't translated, on a 68000 emulator. The release build is all translated code.

The release archives aren't signed. macOS blocks the app the first time: allow it in System Settings → Privacy & Security → Open Anyway. On Windows it's More info → Run anyway.

## Development

`mise run test` builds and runs the tests. Tests that need the ROM read it from `$RODLAND_ROMSET` and skip without it. `mise run parity` replays the input logs in `tests/fixtures/` and compares the port with MAME's [reference runs](docs/development.md#reference-runs), frame for frame. `hk install --mise` sets up the git hooks.

Reverse engineering needs a few more tools. Set their paths in a `mise.local.toml` (gitignored):

```toml
[env]
RODLAND_ROMSET = "/path/to/rom"
MAME_BIN = "/path/to/mame"        # reference runs: mise run mame, record, capture
GHIDRA_HOME = "/path/to/ghidra"   # mise run ghidra, import, symbols-export
JAVA_HOME = "/path/to/jdk"        # for Ghidra
```

- [docs/development.md](docs/development.md): reference runs, parity, Ghidra and releases
- [GLOSSARY.md](GLOSSARY.md): the project's terms
- [docs/adr/](docs/adr/): the decisions that are hard to reverse
- [docs/tickets/](docs/tickets/): what's done and what's next
- [re/](re/): symbol names (`symbols.txt` and `symbols-sound.txt`, the single source of truth)
- [AGENTS.md](AGENTS.md): conventions, for people and coding agents

## Launch screen

The port opens on a launch screen, and no game starts until you pick one there. The keys and buttons are the [menu's](#menu).

- **Play** starts the game.
- **Netplay** hosts or joins a game [over the network](#netplay).
- **Options** has **Episode**, 1 or 2, and the menu's settings: fullscreen, volume and controls. Every local game plays that episode, and so does a network game you host. It's remembered for the next run.
- **Quit** ends the program, and so does going back from the first page.

A [network game](#netplay) waits here for the other player, and comes back here when it's over, with the reason under the list.

## Controls

- **Player 1:** the first gamepad: D-pad or left stick, and the south button (A) and east button (B) for buttons 1 and 2.
- **Player 2:** the keyboard: the arrow keys, and Z and X for buttons 1 and 2. Or the second gamepad, with the same buttons as the first.
- **Button 1** is the rod. It also starts a game, joins one that's on, and continues from the CONTINUE screen, each as the player whose button it is.
- **Button 2** is the ladder. On the CONTINUE screen, each press takes one off the countdown, for either player.
- **F3** resets the game. **F11** or **Alt+Enter** toggles fullscreen.

Without a gamepad, press Z to play as player 2. To play as player 1, or with two on the keyboard, set player 1's keys under Options, on the launch screen or in the [menu](#menu).

The game is on free play, so it needs no coins and has no start button.

For episode 2, set **Episode** under Options on the [launch screen](#launch-screen). The menu during a game doesn't have it, so to change it then, quit and start the program again.

## Menu

During the game, Escape or the gamepad's Guide button opens the menu, and so does leaving the window. The game waits while it's open. Move with the arrow keys or the D-pad, and pick with Return, Space or Z, or on the gamepad with Start or the south button (A). Escape, Guide or the east button (B) goes back, and closes the menu from its first page. Left and right change a value in `< >`, and so does picking it.

- **Options** has **Fullscreen**, **Volume** and **Controls**. They're all remembered for the next run.
- **Controls**, under Options, changes the keys and buttons of one player at a time. **Player** switches to the other one, and **Defaults** puts back both players'. The D-pad and left stick always move.
- **Reset** restarts the game, and **Quit** ends it.

In a [network game](#netplay) the game goes on behind the menu, and your player stands still while it's open. In place of Reset and Quit it has **Leave**, which ends the game for both players and goes back to the launch screen. Leaving the window doesn't open it.

The settings are kept in `config.txt`, in the game's settings folder:

- macOS: `~/Library/Application Support/rodland-arcade/`
- Windows: `%APPDATA%\rodland-arcade\`
- Linux: `~/.local/share/rodland-arcade/`

The menu rewrites the whole file, so comments added to it are lost.

## High scores

The high scores are kept in `hiscores.dat`, in the same folder as [`config.txt`](#menu). A score is saved once its name is in, and also if you reset or quit while you're still typing it, with the letters you have so far. A game that's still being played when you do isn't saved.

To go back to the original's table, delete the file.

[Network games](#netplay) always start from the original's table, and their scores aren't saved.

## Netplay

Two people can play one game over the network, each on their own machine. One of them hosts and is player 1, the other joins and is player 2. On the [launch screen](#launch-screen), pick **Netplay**, and then

- on the first machine **Host a game** and **Start**,
- on the second **Join a game**. Type or paste the first one's address, and press Return.

The address is a name or an IP address. Pasting one with a port, such as `192.168.1.20:7800`, fills in both. If something is wrong, the reason is shown under the form. What you typed stays there until you quit the program.

The same works from the command line. On the first machine:

```sh
rodland --host
```

On the second:

```sh
rodland --join 192.168.1.20
```

On macOS the program is `Rod-Land.app/Contents/MacOS/Rod-Land`.

macOS 15 and later ask the first time whether it may find devices on the local network: allow it.

Every keyboard and gamepad on a machine controls that machine's player: player 1's and player 2's controls both work, and button 1 starts and joins as always.

- **The delay:** inputs are played a few frames late on both machines, so that they have time to arrive. The host measures the connection for 2 seconds and picks the delay. **Delay** under **Host a game** sets it by hand, from 1 to 30 frames of 18 ms, and so does `--host --delay 5`. Raise it if the game stutters.
- **The port** is UDP 7777. For another one, set it on both machines, on the launch screen or with `--host 7800` and `--join 192.168.1.20:7800`.
- **Over the internet with IPv4,** the host has to forward the port in their router, or both use a VPN such as Tailscale.
- **With IPv6** there's nothing to forward, but the host's firewall and router have to let the port in. On the command line, an address with a port goes in brackets: `--join '[2001:db8::20]:7800'`. A machine often has several addresses and may answer from another one than you typed, so if there's no answer, try the host's others.
- **Both need the same version** of the port. The host turns away any other.
- **The episode** is the one set on the host's machine, under Options on the [launch screen](#launch-screen). `--host` takes the one that was last set there. What the other machine has set doesn't matter, and stays as it is.

Nothing pauses or resets a network game: it goes on behind the [menu](#menu). **Leave** in the menu ends it for both players, and so does closing the window. It also ends when nothing is heard from the other machine for 5 seconds, or if the two games are no longer the same.

On Wi-Fi between two Macs, the game can stutter because of the radio that AirDrop and Handoff use. A cable on one of the machines helps, and so does setting the router's Wi-Fi to channel 44 or 149 on 5 GHz, or 6 on 2.4 GHz, which that radio uses itself. Otherwise `sudo ifconfig awdl0 down` turns it off on a Mac, until macOS needs it again or you restart.

The inputs of the last session are in the settings folder, in `net-host.log` or `net-join.log`.

## Licence

[CC0 1.0](LICENSE.md), for this repo's own work. Rod-Land and its program are Jaleco's. Code ported from MAME stays BSD-3-Clause and says so in its file. [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt) lists it with the other third-party code that release builds include.
