# Brawl Recompiled — Classic Co-op Online

A native PC port of **Super Smash Bros. Brawl** (Wii, 2008), made by statically recompiling the game's PowerPC code
(`main.dol` and all 126 `.rel` modules) to C++ with [WiiCompiled](https://github.com/patchzyy/Wiicompiled), extended with **full 2-Player Classic Mode Co-op (Local & Online)**. No emulator: the game runs as a native Windows program.


![Donkey Kong vs the Ice Climbers on Castle Siege, rendered at 4K](screenshots/05_castle_siege.jpg)

**Fork Focus & Compatibility Notice:**
> This fork adds **2-Player Classic Mode Co-op** (both locally and over **F9** online netplay). It is built and tested for **Vanilla Brawl (USA, RSBE01, revision 1) only**. SD-card mods such as **Project+**, **Project+Ex**, **Super Smash REX**, **Brawl Minus**, and **Legacy XP** have **not** been tested with these co-op changes and are unsupported here.

## Screenshots
| | |
|---|---|
| ![Opening](screenshots/01_opening.jpg) | ![Main menu](screenshots/02_main_menu.jpg) |
| ![Character select](screenshots/03_character_select.jpg) | ![Stage select](screenshots/04_stage_select.jpg) |
| ![Castle Siege](screenshots/06_castle_siege_2.jpg) | ![The Subspace Emissary: Kirby](screenshots/07_subspace_kirby.jpg) |
| ![The Subspace Emissary: Kirby vs Mario](screenshots/08_subspace_vs.jpg) | ![The Subspace Emissary's first battle](screenshots/09_subspace_battle.jpg) |
| ![REX's roster](screenshots/10_rex_roster.jpg) | ![A REX match: Ivysaur vs Incineroar](screenshots/11_rex_match.jpg) |
| ![The options menu](screenshots/12_options_menu.jpg) | ![Save states and fast-forward](screenshots/13_save_states_fast_forward.jpg) |
| ![Cheats](screenshots/14_cheats.jpg) | ![The giant fighters cheat](screenshots/16_giant_fighters_cheat.jpg) |

![Battlefield on a 32:9 screen: more of the stage, the HUD kept in the middle](screenshots/15_ultrawide_32x9.jpg)

## Features - Classic Mode Co-op Features (New in This Fork)

- **2-Player Classic Mode Co-op (Local & Online):** Play through the entire Classic Mode campaign with a second human player—either locally on the same PC or online via **F9** netplay.
- **Seamless Character Select & Reserves:**
  - **Local Co-op:** Enter **Solo → Classic** and press **Start** on Controller 2 (or click the top header of Panel 2) to toggle Player 2 between **Human (`HMN`)**, **CPU**, and **None (`N/A`)**.
  - **Online Co-op:** Panel 2 opens automatically as **Human** when a 2-player online session is active.
  - Shared reserve stock pool across all stages, Continue support, and a dynamic **1.4× co-op camera** zoom-out.
- **2-Human Break the Targets:** Both human players enter and play **Break the Targets** bonus stages together (when Panel 2 is set to **CPU**, Player 1 plays solo as usual).
- **Full Boss & Ally Support:** Full co-op support for the **Master Hand & Crazy Hand** final battle and **Pokémon Trainer** ally.
- **Smart CPU Grab-Escape Mashing:** When playing with a CPU partner, the CPU automatically mashes out of normal fighter grabs and **Master Hand / Crazy Hand** grabs based on its CPU level.
- **Clean Online Disconnect Handling:** Closing the window or leaving mid-run immediately notifies the peer and cleanly resets co-op state back to offline mode without hanging.

**No game data is included**: the game's files are read from your own copy of the game.


## Online play

Press **F9** in the game (or Options > Online):

- **Host a room** for 2 players: list it publicly, or keep it to friends, who join with its 5-letter room code.
- **Find rooms** shows public rooms, rooms on your network and rooms over [Tailscale](https://tailscale.com).
- **Join with a code** takes a friend's room code (or an IP address).
- Starting a room hands everyone the host's save and restarts every game into the match together so guest can play classic mode with the host's save.

Over the internet the games connect directly to each other, with no port forwarding: a free matchmaking server only
introduces them (see `server/`). A few home and mobile connections can't be reached that way; if a code never
connects, Tailscale gets around it.

Every player needs this exact build and the same game language configured (Options -> System / Config.toml) and works best
when everyone's `UserData\SD` folder is a copy of the same download). The games run in lockstep: each
frame's controller input is all that is sent, and the games check every frame that they still match. A player's
own controller (port 1) is their player number in the room. Each frame waits for every player's input, so a slow
connection adds input delay (2 to 8 frames, picked from the ping when the room starts).

### Recommended Host Setup (Online Classic Co-op)

- **Wired Ethernet:** Use a wired Ethernet connection on the Host PC to avoid Wi-Fi jitter and lockstep stutter.
- **Full Roster Unlocked:** Use a save file on the Host with **all characters unlocked**, as the 2-player *"Here comes a new challenger!"* unlock battle after Classic Mode has not been tested.
- **60 FPS & 1080p:** By default, the game launches at 120 FPS frame interpolation. Set the Host to **60 FPS** (Frame Interpolation = Off) and **1080p** (`resolution_multiplier = 2.25`) in **Options (`F10`) > Graphics** before hosting.
- **Input Delay Cushion (`Config.toml`):** Add the following lines at the bottom of the Host's `engine\UserData\Config.toml`:

```toml
[netplay]
min_input_delay = 6
```

## Building from source


You need Windows, Python 3, 16 GB of RAM and your own disc image (USA, RSBE01). The toolchain is shared with the
Super Paper Mario port's `toolchain\` folder.

```powershell
# Extract your disc image to Disc\DATA, then:
copy Disc\DATA\sys\main.dol game\main.dol
# Every module pre-linked at its home, plus main_translate.dol (main.dol with the resident modules and the
# Gecko code handler) for the translation:
python wiicompiled\projects\brawl\tools\build_modules.py Disc\DATA\files\module extras\brawl-decomp\config\RSBE01_02 game\brawl_modules.rel wiicompiled game\main.dol
powershell -ExecutionPolicy Bypass -File tools\build-brawl.ps1 -SkipTools
```

`build-brawl.ps1` translates the game and compiles it into `Play\SuperSmashBrosBrawl.exe` and
`Play\engine_usa.dll` (`-SkipTranslate` recompiles only the runtime). The function map comes from the
[Brawl decompilation](https://github.com/doldecomp/brawl), cloned into `extras\brawl-decomp`.

The release (`Brawl Recompiled.exe` plus a hidden `engine\` folder) is made by `tools\build-launcher.ps1` (the
launcher, Windows and Linux, with a portable .NET SDK) and `tools\package-brawl.ps1 -Zip`; `tools\build-linux.sh`
and `tools\package-linux.sh` make the Linux download in WSL from the same translation.

| Folder | What it is |
|---|---|
| `wiicompiled/translator` | PowerPC to C++ static recompiler (C#) |
| `wiicompiled/runtime` | Runtime and Wii SDK HLE (OS, DVD, NAND, SD, WPAD/KPAD, AX audio, VI, GX) |
| `wiicompiled/aurora-main` | Aurora: Wii GX on WebGPU (Dawn / Direct3D 12) |
| `wiicompiled/projects/brawl` | This game's project: function map, module layout, code handler, tools |
| `launcher` | The launcher (WinForms; `linux\` is the same pages in Avalonia) |
| `tools` | Build and packaging scripts |

## Credits

- **Port:** JosiahG
- **[WiiCompiled](https://github.com/patchzyy/Wiicompiled)** (the recompiler and runtime) by patchzyy and
  contributors, GPLv3
- **Aurora** by Luke Street, MIT; Dawn, SDL3 and the other components listed in
  [`wiicompiled/THIRD-PARTY-NOTICES.md`](wiicompiled/THIRD-PARTY-NOTICES.md)
- **Gecko code handler:** USB Loader GX's `codehandleronly` (Gecko OS), GPL
- **[FatFs](http://elm-chan.org/fsw/ff/)** by ChaN (the SD card image), 1-clause BSD
- **Dolphin Emulator** for the reference behaviour of the SD slot and data files (DSP coefficients, Wii system
  files), GPL-2.0-or-later
- Symbol names from the [Brawl decompilation](https://github.com/doldecomp/brawl) and Dolphin's signature database

## License

GPLv3, see [`wiicompiled/LICENSE`](wiicompiled/LICENSE). Bundled third-party components keep their own licenses.

Super Smash Bros. Brawl and all related characters are trademarks and copyrights of Nintendo, HAL Laboratory and
their respective owners. This is an unofficial fan project, not affiliated with or endorsed by Nintendo. This
repository contains no game code or data; the game's disc data is read from your own copy of the game.
