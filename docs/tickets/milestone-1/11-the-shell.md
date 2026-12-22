# 11: The shell

Type: wayfinder:grilling
Status: done
Assignee: Jan (grilling)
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

## Comments

**2026-12-18, before the grilling:** The shell is SDL3, which the build already fetches. SDL3 opens a real window on each platform (an NSWindow on macOS, an HWND on Windows, a Wayland surface on Linux) with native fullscreen and HiDPI. It also provides native message boxes, file and folder dialogs, the macOS app menu, gamepads and audio.

- **Settings work in fullscreen from a gamepad.** That rules out native dialogs for remapping and settings: they live in a menu the port draws in the game window.
- **No second language, likely.** The shell stays C, so there's no Objective-C, Swift or Win32 layer, and no wxWidgets or Qt.
- **Rejected:** GPUI, Slint, Qt and Flutter draw their own controls, so they only imitate the native look. Webview shells (Tauri, webview/webview, Wails) fit a game window badly. Native-widget toolkits (wxWidgets, libui-ng, hiro) don't help once settings live in the game window.

**2026-12-18, resolution:** the shell is one C library on SDL3, with its settings in a menu drawn in the game window (ADR 0012). The game always runs at its own 56.19 Hz, paced by the audio device (ADR 0013). The terms (shell, menu, config, service switch, service coin) are in `GLOSSARY.md`.

- **Its shape.** `src/shell.c` has one call at line 240: present, poll input, pace, run the menu. `main.c` drops SDL's callbacks for a plain `main`, because the game drives (ticket 03). The hybrid's dev play and the release build both link it, and parity keeps its own line-240 call. Reset and quit get back to `main` through `longjmp`, since translated C can't otherwise leave a scene loop.
- **Reset** resets the whole board, as MAME's soft reset does: both CPUs, the YM2151 and both OKIs. RAM is kept, and the program reads `DSW` again as it boots.
- **Pacing.** At line 240 the shell queues the frame's audio, then waits while more than 3 frames (about 53 ms) are queued. That's a config key, because devices differ. VSync is on: a 60 Hz display shows about 4 frames a second twice, and a variable-refresh display in fullscreen shows each frame for its own time. With no audio device, SDL's timer paces.
- **Audio.** There's one SDL audio stream per chip, fed from ticket 10's per-frame buffers: the YM2151's stereo pair at 54,687.5 Hz and each OKI's mono at 30,303 Hz. They're bound to one device, and SDL mixes and resamples them. Routing and gains are MAME's for the board. SDL takes whole-Hz rates, so `SDL_SetAudioStreamFrequencyRatio` sets the exact ones; without it the YM drifts about 33 ms an hour against the OKIs. Volume is a menu setting.
- **Display.** Square pixels, integer scale, nearest-neighbour and black bars (`SDL_LOGICAL_PRESENTATION_INTEGER_SCALE`, as in the Amiga port). The window opens at 3× (768×672), and is resizable and high-DPI. Fullscreen is desktop fullscreen, its own Space on macOS, toggled by F11, Alt+Enter or the green button. There's no 4:3 in milestone 1: the cabinet's 7:6 pixels can't scale evenly. It can come later as a menu option.
- **Controls,** by scancode, so AZERTY keeps the positions.
  - Player 1: arrows, Z for BUTTON1, X for BUTTON2. Player 2 has no keys by default. MAME's player 2 keys sit under player 1's button hand, and MAME's left Ctrl and Alt are out because Ctrl+arrow switches Spaces on macOS.
  - Gamepads use SDL's standard layout: the D-pad and left stick (with a dead zone) move, South is BUTTON1, East is BUTTON2, Start is that player's START, and Back is COIN1. Pads take player slots in the order they connect, and a later one takes the free slot. The keyboard drives player 1 alongside pad 1.
  - Opposite directions pressed together count as neither, on any device, as in the Amiga port.
  - Cabinet keys are MAME's: 1 and 2 START, 5 and 6 COIN1 and COIN2, 9 the service coin, F2 toggles the service switch, F3 resets. Each is also a menu item, so a gamepad alone can enter test mode.
  - Remapping is in the menu. Each player gets one key and one gamepad button for each direction, BUTTON1, BUTTON2 and START. The coins and the service coin are bound once for both. The player presses what to bind, and the config stores SDL's scancode and button names. The D-pad and left stick always move.
- **The menu** opens on Esc, the Guide button, or losing focus. Esc no longer quits: that's the menu, the close button or Cmd+Q. It's drawn with `SDL_RenderDebugText` over the frozen frame at 256×224, so no font ships. The game and audio pause while it's open, because the line-240 call doesn't return. Entries: Resume, Controls, DIP switches, Video, Audio, Service switch, Reset, Quit. The arrows or D-pad move, Z or South picks, and Esc or East goes back. Back+Start was rejected: the shell would have to hold both from the game until it knew which was meant.
- **The config** is `key = value` lines with `#` comments, parsed by a page of C. It lives in `SDL_GetPrefPath`'s folder for `rodland-arcade`, apart from the Amiga port's `rodland`: `~/Library/Application Support/rodland-arcade/`, `%APPDATA%\rodland-arcade\` and `~/.local/share/rodland-arcade/`. The menu rewrites the whole file on each change, so comments added by hand are lost. With no file, the defaults hold and the file is written at the first change. A bad line or value is skipped and logged with its line number, and its default holds; the shell always starts. The file's name is the feature ticket's call.
- **DIP switches** are named as MAME names them, with MAME's factory defaults. A change in the menu changes the live `DSW` word at once, as on the board. The menu says most settings take effect at the next reset, and offers one.
  - Difficulty follows the program: `$40` is hard and `$20` is hardest, the reverse of MAME's labels (ticket 09).
  - SW2 1 and 2 show as "SW2 1 (unused)" and "SW2 2 (unused)", off by default, so their carry can be reached as on a board.
- **The ROM** is looked for in this order: a path on the command line, `RODLAND_ROMSET`, the path saved in the config, then a message box and SDL's folder dialog, whose choice is saved. There's no lookup beside the executable.
  - The box's title is "Rod-Land needs the game's ROM", and its text "Choose the folder that holds the ROM files."
  - A folder that doesn't load gets "That folder doesn't hold the Rod-Land ROM: <the loader's reason>", and the dialog opens again. Cancelling quits without a message.
  - The loader also reads the files inside any `.zip` in the folder, matched by SHA-1 as before, through miniz (FetchContent, with its notice in `THIRD-PARTY-NOTICES.txt`). `AGENTS.md` already says zipped dumps work.
- **No input log.** A bug seen in play is reproduced by recording the same play in MAME, then running `capture` and `parity`. Live DIP changes wouldn't fit ADR 0007's one `DSW` word anyway.
- **Packaging.** On a `v*` tag, a workflow builds three unsigned archives and attaches them to a GitHub Release:
  - macOS: `Rod-Land.app`, universal (arm64 and x86_64), zipped, with `THIRD-PARTY-NOTICES.txt` and `LICENSE.md` beside it. The notices are also in `Contents/Resources`, so they travel with the app.
  - Windows: a zip of `rodland.exe`, linked with the static C runtime so it needs no Visual C++ redistributable, with the notices and the licence.
  - Linux: a tar.gz of the binary, built on the oldest Ubuntu runner for an old glibc, with the notices and the licence. SDL loads X11, Wayland and the audio libraries at run time.
  - There's no signing, notarisation, installer, AppImage or Flatpak. The first tag comes when the release build plays the game, since Musashi never ships (ADR 0009).
- **CI** without the ROM stays as it is, plus one shell test: the config round-trip (parse, defaults on bad lines, write back). Nothing in CI runs with the ROM, ever. The ROM and the reference dumps stay on the developer's machine (ADR 0002), so parity stays local in `mise run test`. A self-hosted runner holding the ROM was rejected.
- **For ticket 12,** five pieces, each one agent session:
  1. **The shell core.** The plain `main`, the line-240 call, the display, the keyboard and gamepad defaults, the cabinet keys, timer pacing, the ROM lookup with its box and dialog, and reset and quit, all in the hybrid's dev play. Needs nothing else.
  2. **Zip reading.** miniz in the loader, with its notice. Independent of the rest.
  3. **Config and menu.** The config, the menu, remapping, the DIP switches and the pause on losing focus. Needs piece 1.
  4. **Audio.** The three streams, MAME's gains and pacing on the audio device. Needs piece 1 and ticket 10's audio piece.
  5. **Packaging.** The release workflow. It comes last, because nothing ships until the release build plays the game.

**2026-12-22, amended:** the port needs no coins and no operator settings, so the DIP switches leave the menu.

- The game always runs on free play. The coin, service coin and service switch keys are dropped, and so is COIN1 on a gamepad's Back.
- Difficulty stays at Normal, and service mode can't be reached. Both may come back in a launch menu, an upcoming feature with no ticket yet (see the map).
- `DSW` is fixed at `$B8FF`. Lives, the default episode and demo sounds stay at their defaults, and screen flip isn't supported (milestone 1 build, ticket 12).
- The program's own code for all the switches stays, and parity still feeds it each run's `DSW` word.
