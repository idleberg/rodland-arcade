# 11: The shell

Type: wayfinder:grilling
Status: open
Assignee:
Blocked by: 06 (The repo's licence)

## Question

What does the player-facing shell around the game look like on macOS, Windows and Linux?

- Control mapping: keyboard and gamepad defaults for two players, coin and start keys, the service switch, and whether they can be remapped.
- The config file: its format and location per platform, the DIP settings in it, and what happens when it's missing or invalid.
- Fullscreen toggle, window scaling, and pacing at 56.19 Hz on 60 Hz displays.
- Audio output: mixing ticket 10's per-frame chip buffers (the YM2151 at 54,687.5 Hz, each OKI at 30,303 Hz), resampling to the device's rate, the audio device, and keeping audio and video in step at 56.19 Hz.
- Where the port looks for the ROM, and what it says when it isn't there (wording per the ROM convention in `AGENTS.md`).
- Packaging per platform, with the licence notices from ticket 06.
- CI: what runs without the ROM, and whether anything runs with it.
