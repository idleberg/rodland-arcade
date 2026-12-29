# Rod-Land arcade port

A native port of the arcade Rod-Land, translated routine by routine from the original 68000 program. Terms follow the Amiga port's where the concept is the same.

## Language

### Time

**Frame**:
One pass of line 240, the start of vertical blank: 106,778 main-CPU cycles, about 56.19 per second, counted from 1 at power-on. Frames always advance, whether or not the game logic keeps up, and the main CPU's level 2 interrupt comes once per frame except during the power-on test, which runs with it masked.
_Avoid_: tick, vblank count, IRQ count

**Tick**:
One pass of a scene loop: wait for the next frame, update the sound, run one step of game logic. Normally one per frame.
_Avoid_: frame, step

**Slowdown**:
When a tick doesn't finish within its frame, so it takes two frames and the game runs at half speed until the load drops. The original has it, and so do parity and the tests against it, but not the builds that are played, unless they're built with it.
_Avoid_: lag, frame drop

**Charge**:
The original's cycles for one basic block, added to the clock by the translated code when it enters the block. Code still on Musashi is timed by Musashi instead.
_Avoid_: cost, tick

**Timer-A tick**:
One pass of the sound program's work, once per period of the YM2151's timer A (10,240 sound-CPU cycles, about 12 per frame): read main's command, echo it, advance every active sound. A long one, such as a song start, outlasts several periods, and those periods are lost.
_Avoid_: tick (the main program's), sound frame

**Echo**:
The sound program's copy of main's command, written back at its next timer-A tick, which main polls for to know the command arrived.
_Avoid_: ack, reply

### Game

**Episode**:
One of the game's two paths from round 1 to an ending: episode 1 or episode 2. It's chosen when a game starts, by a DIP switch's default or a code on the start screen, and stays the same until that game ends. In the builds that are played, the switch is a setting on the launch screen, and there's no code.
_Avoid_: chapter, campaign, mode

### Verification

**Master run**:
A recorded play of the original in MAME, plain play without cheats, replayed to produce an input log and its reference dumps. Continuing with a coin after a game over is plain play. Each one is named for what it covers: `attract`, `smoke`, `episode1`, `episode2`, `freeplay`.
_Avoid_: recording, session, playthrough

**Input log**:
The port's own record of a master run's inputs: the DIP switches once, then the raw input port words for each frame. Converted from MAME's `.inp`, which the port never reads.
_Avoid_: recording, inp, replay file

**Reference dump**:
The original's memory at line 240 of one frame, before that frame's level 2 interrupt, taken in MAME and used as ground truth.
_Avoid_: RAM dump, snapshot

**Parity**:
The port's state matches the reference for the same input log, frame for frame.
_Avoid_: accuracy, correctness

**Parity mask**:
Memory left out of a parity compare because the port can't match it, such as the dead stack below each stack pointer.
_Avoid_: ignore list, exclusions

**Settled frame**:
A frame at whose line 240 the main program was waiting for the frame, not in the middle of a tick. Only settled frames are compared for parity. Sound parity has its own settled frames: those at whose line 240 the sound program was waiting for its next timer-A tick.
_Avoid_: stable frame, clean frame

**Sync**:
In parity, the reference's trace overriding the cycle model on where a frame ends: at `wait_vblank` in a settled frame, at the PC and USP where the original took the level 2 interrupt in an overrun one. It also feeds both sides of the sound handshake: main's echo reads, and the sound program's command reads and resets.
_Avoid_: sync point (the Amiga port's term, for fixed addresses only)

**C frontier**:
The last frame of a master run through which Musashi ran none of the main program, from power-on and interrupt handlers included: everything up to it ran as translated C. `parity` reports it per run, and each translation slice moves it to its own frame N. The sound program has its own, counted the same way.
_Avoid_: progress, coverage

**Model miss**:
A tick whose length the cycle model got wrong, or a level 2 interrupt it placed out of sync's window, as parity reports it. On the sound side, a frame where only one of the two sound programs was waiting for its next timer-A tick. Misses don't fail parity.
_Avoid_: desync, drift

**Handshake miss**:
A command, echo or sound reset that sync overrode because the port's own came out different, as parity reports it. An echo the port shows one read before MAME isn't one. Like model misses, they don't fail parity.
_Avoid_: latch error, sound miss

### Shell

**Host**:
What the translated game runs on in place of the arcade board: the clock, the interrupts, the sound CPU, and what happens where the C goes on in the original, which is only for the test mode. There are two, and a program has one of them: the hybrid, which runs that on Musashi, and the release build's, which has nothing of the original. The machine that opens a network game is the netplay host.
_Avoid_: platform, backend, runtime

**Shell**:
The program around the game that the player sees: the window, input, audio, the config, the launch screen, the menu, and the call the game makes at each line 240. The hybrid's dev play and the release build share it. Parity has its own line-240 call.
_Avoid_: frontend

**Launch screen**:
What the shell shows on black before the game boots: PLAY, NETPLAY, OPTIONS and QUIT. It looks and works like the menu and has the same settings pages, with the episode as one more setting, but there's no game behind it to pause or reset. A network game is hosted or joined here, waits for its other player here, and ends here with the reason.
_Avoid_: launcher, launch menu, main menu, title screen (the game has its own)

**Menu**:
The shell's settings menu, drawn in the game window over the game, so it works in fullscreen from a gamepad. It pauses a local game. A network game goes on behind it, with this machine's player standing still, and there it has LEAVE in place of RESET and QUIT.
_Avoid_: OSD, overlay, settings screen

**Config**:
The shell's settings file, in `key = value` lines: the bindings, the video and audio settings, and the ROM's path.
_Avoid_: ini, settings file

**Service switch**:
DIP switch SW1 8. On at power-on, it puts the game in test mode, which only a reset leaves. Turned on during play, it freezes the game until it's off.
_Avoid_: test switch

**Service coin**:
SYSTEM bit 5: a button that adds one credit per press, whatever the coinage.
_Avoid_: service button

### Netplay

**Netplay host**:
The machine that opens a network game and waits for the other one, the joiner. Its player is player 1, it sets the delay, both machines play the episode that's set on it, and it turns away a joiner with another version.
_Avoid_: host alone (that's what the game runs on; only what players read says it, such as the launch screen and the README), server

**Delay**:
How many frames after it's read an input is played, on both machines, so that it has time to reach the other one. The netplay host picks it from the ping before the game starts, unless its player sets it, and it stays the same for the session.
_Avoid_: lag, latency, input lag

**Stall**:
A frame that waits because the other machine's input for it isn't there yet. The last picture stays, and the window still answers. After 5 seconds with nothing from the other machine, the session ends.
_Avoid_: freeze, pause, slowdown (the game's own)

**Desync**:
The two machines' games are no longer the same: their work RAM differs at a frame where both compare it. It ends the session.
_Avoid_: model miss (parity's)
