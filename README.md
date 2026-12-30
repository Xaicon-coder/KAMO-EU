<p align="center">
  <img src="assets/icon/kamo-icon.png" width="128" alt="KAMO icon">
</p>

<h1 align="center">KAMO-EU</h1>

<p align="center">
  <b>Kirby & The Amazing Mirror + Online &mdash; European version (B8KP)</b><br>
  The game recompiled to run natively on PC, with online co-op for up to four players.
</p>

<p align="center">
  <img alt="Status: stable" src="https://img.shields.io/badge/status-stable-green">
  <img alt="Platform: Windows" src="https://img.shields.io/badge/platform-Windows-blue">
  <img alt="License: MIT (KAMO sources)" src="https://img.shields.io/badge/license-MIT-green">
</p>

<p align="center">
  <a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>

> [!IMPORTANT]
> **KAMO-EU is a stable European adaptation of the original USA KAMO project
> ([OmegaElMegadivo/KAMO](https://github.com/OmegaElMegadivo/KAMO)) to Kirby & The Amazing
> Mirror (Europe, En,Fr,De,Es,It, game code B8KP). The project’s first stable release is
> available: some specific features remain beta.**
>
> KAMO-EU does not include the game. You need your own legally dumped ROM of **Kirby & The
> Amazing Mirror (Europe, En,Fr,De,Es,It)** (SHA-1
> `6f478a455383a2a12378f292581dfd7300300700`); no BIOS is needed. KAMO-EU is an unofficial fan
> project, not affiliated with, endorsed or sponsored by Nintendo or HAL Laboratory. Kirby and
> all related names are trademarks of their respective owners.
>
> This fork adapts the original USA [KAMO](https://github.com/OmegaElMegadivo/KAMO) project by
> OmegaElMegadivo to the European ROM.

## About

Kirby & The Amazing Mirror was built around four-player co-op, but playing it that way has always
meant four Game Boy Advance systems, four cartridges and link cables. KAMO brings the game to PC
and replaces the link cable with the internet: create a room, invite your friends or open it to
everyone, and explore the Mirror World together.

The game's machine code is translated to C++ ahead of time from your own ROM (static
recompilation with [GBARecomp](https://github.com/mstan/gbarecomp)) and runs natively; there is
no CPU emulator. The Game Boy Advance hardware around it (graphics, sound, timers, link cable) is
reproduced by the GBARecomp runtime.

## Status

| | |
|---|---|
| European ROM (B8KP) port | ✅ Stable: recompiled EU game, fully static, widescreen hooks remapped |
| Single player | ✅ Playable |
| True widescreen 16:9, single player | 🧪 Beta: four view distances, HUD at the screen edges |
| Online co-op, 2 players (public and private rooms) | ✅ Tested between two PCs |
| Online co-op, 3–4 players | 🧪 Testing: no port to open (direct ICE links, 0.6.0); not yet played between real PCs |
| LAN / Direct IP rooms, 2–4 players, no sign-in | 🧪 Testing: not yet played in a real match |
| Continue an online match | ✅ |
| Installer and automatic updates | ✅ |
| Interface languages | ✅ English, Spanish, Italian, French and German: the system's, or the one chosen in **Options > Display** |
| Coverage of every level, boss and sub-game in multiplayer | 🔨 In progress |
| macOS and Linux builds | 🧪 Testing: build from source, untested |
| Android | 🧪 New in 1.2.0, for 64-bit phones with Android 9 or later. Do not use the APK of 1.0.0, which lacks the menu's pictures and fonts |

See the [roadmap](docs/ROADMAP.md) for details.

## Playing

KAMO-EU needs 64-bit Windows 10 or later (for macOS and Linux see [Building](#building)).

1. Download the latest stable release from the
   [releases](https://github.com/Xaicon-coder/KAMO-EU/releases) page:
   `KAMO-EU-Setup-<version>.exe` (installer) or `KAMO-EU-<version>-Windows-x64.zip` (portable),
   and run it. It asks for your ROM once: only the European release (En,Fr,De,Es,It), SHA-1
   `6f478a455383a2a12378f292581dfd7300300700`, is accepted, and KAMO only remembers where the
   file is. The portable zip asks for the ROM the first time it starts. There are no macOS or
   Linux downloads yet: build KAMO-EU from source ([Building](#building)) and start `./KAMO`.
2. KAMO opens on its menu: **Play alone**, **Play online** or **Options**.
3. In the game, **F1** or **Esc** (or a stick click, L3 / R3, on a gamepad) opens the game menu: display
   and sound options, the keyboard and gamepad buttons, save states and the shortcuts, alone and
   online. **Back to main menu** there, or closing the window, returns to KAMO's menu. Every menu
   works with a gamepad too (B goes back).
4. Keys: arrows move, **Z** is A (jump), **X** is B, **C** / **V** are L / R, **Enter** is Start,
   **Right Shift** is Select. On a gamepad the d-pad or the left stick moves. Keys and gamepad
   buttons change in **Options > Controls** or in the game menu. With a gamepad, text fields
   (names, room address, passwords, chat) open an on-screen keyboard. A controller SDL does not
   know works once a `gamecontrollerdb.txt` with its mapping is placed next to `KAMO.exe`.

**16:9 screens.** The game was made for the GBA's 3:2 screen, so full screen on a 16:9 monitor
leaves bars at the sides. **Options > Picture > Picture** (also in the in-game menu,
F1 / R3) chooses how the picture fills it:

- **Original** keeps the bars.
- **Stretched** covers them, alone and online (each player chooses for their own screen): the
  picture gets wider and shows no more of the level.
- **Widescreen** (beta, near / medium / far / farthest) shows more of each room instead, with
  the game's own scenery; farther shows more of the room with smaller pixels, and the HUD stays
  at the screen's edges. Single player only (online plays Original), and menus, maps, cutscenes
  and narrow rooms keep black bars.

**Graphics level.** **Options > Picture** also has one choice for how much work the picture is:
**Low** (half the frames, for a slow device), **Balanced** (sharp pixels), **High** (HQ2x), **Maximum**
(HQ4x), or **Automatic**, which follows a performance test. On Windows and Android a new copy of KAMO runs that
test once, for a few seconds, after you choose your ROM; you can skip it, or run it again from the
same page. A copy you already play keeps your settings (**Custom**). Android has no HQ2x-HQ4x yet, so its levels end at Balanced.

**Picture.** **Options > Picture**, also in the in-game menu:
- **Half the frames** (single player): draws one frame of every two; the game keeps its speed.
- **Image filter:** Sharp pixels (the original look), Smooth, or HQ2x, HQ3x and HQ4x, which
  round off the edges of the pixel art and use more CPU.
- **Screen colors:** Vivid (the game's colors as they are), or those of a Game Boy Advance or
  GBA SP screen.
- **Scanlines:** off, light, medium or strong.

Online, each player picks their own. Options has the same three groups as the in-game menu
(F1 / R3): Display (window, full screen, FPS), Picture and Sound (volume, enhanced audio).

**Updates.** On Windows KAMO looks for a new version when it opens and installs it by itself, or, with
**Options > Game > Updates** on **Tell me and I decide**, waits for you to press **Update**.
On Android it does the same with the release's APK, when there is one: Android itself asks you before it
installs it, and on mobile data KAMO never downloads without asking.

**Graphics card.** The processor draws the game; the graphics card only scales the picture to the
window. On a PC with two (most gaming laptops) KAMO asks for the dedicated one. **Options >
Display > Advanced > Graphics card** shows the one in use and lets you pick the integrated one or
none; a change applies the next time KAMO starts.

Each time its menu opens, KAMO checks for a new version and updates itself after checking the
download's size and SHA-256 against the release: an installed copy runs the new installer, a
portable copy (the zip) swaps its own files for the new ones and opens again. Your settings, ROM
path, saves and sign-in stay as they are. It also works from
[RecompLauncher](https://github.com/elripalda/RecompLauncher): the release zip carries a
`recomplauncher.json`, and the launcher hands KAMO the ROM and installs the updates. There Play goes
straight into the game (quit it to reach the menu, online rooms included), and the main settings are on
the game's page. On macOS and
Linux KAMO does not check for updates: download new versions from the
[releases](https://github.com/Xaicon-coder/KAMO-EU/releases) page, or build them from source.

### Online

1. **Play online**. The first time, sign in with Discord (the lobby server needs it; KAMO
   remembers it). Then create a room (public, or private with a password) for
   two to four players, or join one from the list.
2. Everyone presses **I'm ready**; the host presses **Start match**. In the game choose
   **Start Game > Multi Player**; player 1 confirms.
3. To stop, open the menu (**F1**, **Esc** or a stick click) and choose **Save and leave**, or
   close the game window: the online match is saved and the next one goes on from there
   (see **Your progress** below). The menu does not pause the match, and Esc never leaves it.

If a player stops answering, the others see **Waiting for player N** over the game; after 20
seconds the match ends. In rooms of three or more, the host's **Start match** waits until every
player reaches the host's PC. `netplay\online.log` and `netplay\crash.log` in KAMO's folder say
what went wrong.

In the room, players can **chat**, the host wears a **crown**, and a **Connection** line says
whether the host's port is open and which players reach it.

**LAN / Direct IP.** The button at the bottom right of **Play online** switches to rooms without
the lobby server or a sign-in, for two to four players. Rooms on your network are listed; friends
elsewhere type the host's address under **Join by address**, and the host forwards UDP port 7777
on the router. Windows Firewall on the host must let KAMO in, and on each PC that should list
LAN rooms; otherwise type the host's address.

**Your Kirby.** Pick your Kirby's colour in **Options > Your Kirby**: every player in the match sees
your Kirby in it. Small names under the Kirbys are there too, as a beta (off by default).

**Input lag.** With **Automatic** (the default) the match starts from the room's pings and then
adjusts the delay by itself while you play. A number in **Options > Online** fixes it instead:
lower responds sooner, higher stutters less. Press **F** while playing online to see the
connection (lag, delay, margin, rollback) and what a frame costs your PC.

**Speed.** Every PC runs the consoles of every player, so the match goes at the pace of the
slowest PC: a frame lasts 16.7 ms, and a PC that needs more for three or four consoles slows
everyone down. The **F** line marks that PC as **slow**; closing other programs, plugging the
laptop in and the Sharp pixels filter help. A slow PC no longer raises the input delay.

**Your progress.** Alone and online share one save: every match starts from each player's
single-player save, and each saved match writes your console's save back to it (**Options > Online >
Copy my online progress to my single-player save**, on by default), if that save is still the one
the match started from. The previous file is kept as `.before-online.bak`.

**Where saves go.** Your game and save-state slots are in the `saves` folder inside KAMO's folder
(`saves\kirby-amazing-mirror.sav`, `saves\states\`). A save that sat next to the ROM from an older
version is copied there the first time. Uninstalling asks whether to delete them; by default they stay.

**Recordings.** With **Options > Game > Record my games** on (off by default), KAMO records what you do when
you play alone in `diagnostics/replays`, about 5 MB a minute, to send with a bug report. It deletes its
recordings after a week.

**When something fails**, KAMO says what happened and what to do, with an error code, and keeps a
log of the room and the match in `netplay\online.log` next to `KAMO.exe` (`netplay/online.log`
on macOS and Linux; send it with a bug report).

Everyone needs the same KAMO version and the same ROM, and a match saved with one KAMO version can
only be continued with that version.

How online play works is described in [docs/MULTIPLAYER.md](docs/MULTIPLAYER.md).

## Building

See [`recomp/README.md`](recomp/README.md) (Windows, Linux and macOS). The build recompiles your
own ROM locally; nothing generated from it is committed.

## Project layout

| Path | Contents |
|---|---|
| `recomp/` | The game host and KAMO's menu, the game configuration (`game.toml`), KAMO's patches to GBARecomp, its recomp-net and recomp-ui, installer and package files |
| `external/gbarecomp` | GBARecomp: recompiler and runtime (vendored, with KAMO's patches) |
| `external/recomp-ui` | recomp-ui: online lobby backend, in-game menu, Dear ImGui (vendored) |
| `tools/` | Build script with a RAM watchdog, the test suite and the packaging script (`.ps1` for Windows, `.sh` for Linux and macOS) |
| `android/` | The Android app |
| `docs/` | Multiplayer design and roadmap |

## Contributing

Bug reports and pull requests are welcome; see [CONTRIBUTING.md](CONTRIBUTING.md). Keep game
content out of the repository: no ROMs, BIOS files, saves, save states, extracted assets, code
generated from the ROM, or screenshots of the game.

## Credits

- [KAMO](https://github.com/OmegaElMegadivo/KAMO) by OmegaElMegadivo (MIT): the original
  USA project this European port is based on.
- [GBARecomp](https://github.com/mstan/gbarecomp) by Matthew Stanley, used under the PolyForm
  Noncommercial License 1.0.0, with its components
  [arm-recomp-core](https://github.com/mstan/arm-recomp-core),
  [recomp-net](https://github.com/RetroPortingToolKit/recomp-net) and
  [rbengine](https://github.com/RetroPortingToolKit/rbengine) (MIT). KAMO also carries
  recomp-net 0.1.12's LAN room module, unchanged (`recomp/patches/recomp-net-0002-lan-room.patch`).
- [libjuice](https://github.com/paullouisageneau/libjuice) by Paul-Louis Ageneau (MPL-2.0),
  built into recomp-net unchanged: the ICE links that connect online players with no port to open.
- [hqx](https://github.com/grom358/hqx) by Maxim Stepin and Cameron Zemek (LGPL-2.1-or-later),
  included in GBARecomp: the HQ2x/HQ3x/HQ4x image filters, shipped as the separate, replaceable
  `gbarecomp-hqx.dll` with its source.
- [recomp-ui](https://github.com/mstan/recomp-ui) (MIT): the online lobby, the in-game menu and its
  copy of [Dear ImGui](https://github.com/ocornut/imgui) (MIT), used for KAMO's menu.
- [Inno Setup](https://jrsoftware.org/isinfo.php): builds the installer.
- [KNID](https://github.com/sweatyeggs69/KNID) by sweatyeggs69 (MIT): KAMO versions up to 0.1.x
  were built on it.
- [SDL](https://libsdl.org) and [zlib](https://zlib.net).

Full license texts are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## License

KAMO's own sources are released under the [MIT License](LICENSE). Builds include GBARecomp and
are therefore limited to noncommercial use (see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
