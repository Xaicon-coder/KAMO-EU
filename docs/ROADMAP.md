# Roadmap

KAMO runs Kirby & The Amazing Mirror as a static recompilation on GBARecomp. The interpreter-based
runtime used up to 0.1.x was retired in 0.2.x.

## KAMO-EU 1.0.0 release gates

- [x] RecompLauncher manifest passes the schema and the Windows package ships it at zip root.
- [x] RecompLauncher data uses `RECOMPLAUNCHER_DATA` instead of files under the executable install.
- [x] RecompLauncher save, settings and log paths are declared for backup and uninstall handling.
- [x] The complete automated suite passes: boot, link2, link4, subgames, net-delay,
  net-rollback and peers4.
- [x] Started through RecompLauncher, KAMO copies no older saves or settings into the launcher's data
  folder (1.2.2, as its rules ask).
- [ ] The Windows download starts on a PC without MSYS2: 1.0.0 lacks `SDL3.dll` and does not; 1.0.1
  ships it (to be checked with the packaged 1.0.1). Later packages are checked by
  `tools/kamo_check_package.ps1`, with an empty game on every change and with the real one before
  a release.
- [ ] A real 3–4-player match is verified between separate PCs.
- [ ] A portable release is package-tested together with a standalone start without the launcher.
- [x] The final stable release is published as a full GitHub release, not a pre-release.

## 1. The game on PC

- [x] Game recompiled to C++ from the player's own ROM; nothing generated is committed
- [x] No BIOS needed: BIOS calls serviced natively, in single player and online
- [x] Cold boot to gameplay through recompiled code
- [x] KAMO's own menu: ROM setup, Play alone / online, options, keyboard keys
- [x] Back to the main menu from the game
- [x] Pixel-art main menu, and the same look on every menu screen (0.4.0)
- [x] Stretch the picture to fill a 16:9 screen (Options > Display and sound): the window opens
  16:9 at the chosen size, switches shape when stretch is turned on or off from the game menu, and
  exclusive full screen keeps the desktop resolution instead of switching the monitor to 720x480
  (checked on a 1920x1080 screen; Recomp report)
- [ ] True widescreen (beta, single player; Options > Picture > Picture, which also
  holds Original and Stretched): a 16:9 view whose
  margins show the room's own tiles, at four distances from 284x160 to 384x216 (farther
  shows more of the room on every side, with smaller pixels; 320x180 and 384x216 scale to
  1080p and 1440p exactly). The tiles are read from the room tilemaps the game keeps in memory, and
  checked every frame against the screen. At a room's edge (any side) the picture slides
  instead of showing past it; menus, maps, cutscenes and rooms narrower than the view get black bars. Enemies and
  items in the margins are drawn too, and spawn outside the view rather than in it (the game's
  sprite limits and object spawn/despawn windows grow with the view); background layers are
  stretched over the view instead of repeated.
  The HUD stays put at the screen's edges: the phone top left, the ability, lives and health
  bottom left, the area name bottom right; the other Kirbys' icons and offscreen markers too. The in-game menu (F1 / R3) changes it too, while playing.
  Checked in the hub and the title demo levels. Still to do:
  a real playthrough, and an online view policy
  ([issue #18](https://github.com/OmegaElMegadivo/KAMO/issues/18) of the original KAMO)
- [ ] Image filters in Options: sharp pixels, smooth, HQ2x/HQ3x/HQ4x (built; not yet checked in
  the game)
- [ ] Graphics card choice in Options > Display > Advanced (dedicated by default on laptops with
  two, integrated, or none); to be checked on a laptop with two
- [x] Game menu (F1, Esc, a stick click) in KAMO's look and language, with the Display and sound
  options (kept for the next game) and the list of shortcuts (0.5.0)
- [x] Options and the game menu offer the same settings, in the same groups (Display, Picture,
  Sound): full screen mode, FPS, screen colors (vivid, GBA, GBA SP), scanlines and enhanced
  audio are in both and kept for the next game; the game menu's separate Audio switch is gone
  (volume 0 mutes)
- [ ] Windows: KAMO opens at once when a mouse, keyboard or controller does not answer Windows; it
  waited up to a minute (1.1.1, to be checked with a real gamepad)
- [ ] Windows: an online match does not stop when a device is connected or removed while another one
  does not answer (1.2.1; to be checked with a real gamepad, online)
- [x] Every menu works with a gamepad or the keyboard (B / Esc goes back), and stays centred on a
  big or full-screen window (0.5.0)
- [x] KAMO's menu, the in-game menu, the online banners and the Windows installer are available in
  English, Spanish and Italian, following the system language; `KAMO_LANG` (`en`, `es`, `it`,
  `fr`, `de`) overrides it everywhere but in the installer
- [ ] French and German everywhere too, and the language chosen in Options > Display (automatic by
  default); to be checked in the game, and the texts by a native speaker
- [ ] Keyboard A = Z, B = X by default; the left stick moves; keyboard and gamepad buttons change
  from the game menu (F1 > Keyboard / Gamepad) and apply at once (0.6.3, to be checked)
- [ ] Full gamepad support in KAMO's menu (Recomp reports): gamepad buttons change from
  Options > Controls too; every text field (names, room address, passwords, chat) opens an
  on-screen keyboard when reached with a gamepad; a `gamecontrollerdb.txt` next to KAMO.exe adds
  mappings for unusual controllers. Built and checked with the keyboard standing in for a gamepad;
  still to be checked with a real gamepad
- [ ] Graphics levels (Options > Picture), from half the frames for a slow PC to HQ4x, and a short
  performance test that chooses one the first time a new copy starts (Windows and Android; to be
  checked on a slow PC and on a phone)
- [x] KAMO no longer records every single-player game (about 5 MB a minute, never deleted): it is an
  option for bug reports, and recordings go after a week
- [x] `KAMO.exe` a quarter smaller on Windows (205 to 152 MB): the recompiled game is built with `-Os`
- [ ] Lighter on slow PCs, a picture scaled by the graphics card up to 4K, texture packs and mods:
  plan and measurements in `docs/passaggio/grafica.md`
- [x] The three multiplayer sub-games with four consoles (test `subgames`)
- [x] Every function the ROM points to is recompiled (`tools/kamo_find_functions.py`, 1.2.0): matches
  stopped at the 500 or so that were not, for example on the game's menus (test `menus`)
- [ ] Coverage of the whole game, including bosses
- [ ] Full single-player playthrough without issues

## 2. Online co-op

- [x] Whole-session netplay: every PC runs all consoles, only input crosses the network
- [x] Rollback for two players, delay-sync for three or four
- [x] Online lobby: public and private rooms, up to four players, UDP relay
- [x] Two players between real PCs over the internet
- [x] Shared match saves, and continuing the newest one (`--continue-online`)
- [ ] Four players between real PCs (rooms of 3-4 launch over the host relay and play on one PC;
  since 0.6.0 over ICE, with no port to open: to be played between real PCs)
- [x] Continue a match from the room
- [x] Room chat, host crown, and a connection line in the room (0.4.0)
- [x] Connection readout in the game (F) and an online log with 30 s summaries (0.4.0)
- [x] Starting input delay sized for the host relay; a fixed delay is respected (0.4.0)
- [x] Each player's Kirby colour, seen by everyone
- [ ] Small names under the Kirbys, so they stay put when a Kirby puffs up (beta: off by
  default, Options > Your Kirby)
- [ ] The same colour for your Kirby when playing alone
- [x] Gamepad menu on a stick click (L3 / R3) or Guide, not Start + Select, which Kirby uses
  (Select drops the copy ability, Start pauses every player) (0.6.1)
- [x] Host relay over ICE: no port to open or UPnP on any PC (0.6.0; not yet tested between
  real PCs)
- [ ] TURN or the server relay for networks that block direct ICE links
- [x] Fixes from a real three-PC match: a silent player ends the match after 20 s with a banner,
  rooms of 3+ start only once everyone reaches the host, delay capped (start 7, 10 for 3+),
  online.log and crash.log say what failed (0.5.1)
- [x] Online menu (F1, Esc, a stick click) like the one alone, with Save and leave; Esc never
  leaves a match (0.5.1)
- [x] No console window next to the game on Windows (0.5.2)
- [ ] Write online progress back to each player's single-player save (on by default, Options >
  Online; the host's save checked in a 2-window match, a guest's progress not yet)
- [x] LAN / Direct IP rooms of 2-4 players from the menu, no sign-in: played between real PCs
  over Radmin VPN with 2 and 3 players (0.6.2)
- [x] Join a listed LAN room at the address its announce came from (Radmin VPN) (0.6.3)
- [ ] Raise the delay when many small waits slow the match (48-51 fps at delay 3), and a clear
  "Play on LAN / Direct IP" button on the Discord sign-in screen (0.6.4, to be checked)
- [ ] Even input margins between players: delay never under the link, ahead seat paced (0.6.3,
  to be checked)
- [ ] Online rooms: everyone presses I'm ready, as in LAN rooms (0.6.3, to be checked)
- [ ] A slow PC no longer raises everyone's input delay: a raise that buys no pace is taken back
  (three windows, one slow: the delay stays at 3 instead of climbing to 8; to be checked between
  real PCs)
- [ ] Lighter frames with three or four players: a fast session digest and longer spans for
  linked consoles (rollback, on a Ryzen 9 5900HS: 3 players 15.5 -> 11.0 ms a frame, 4 players
  21.4 -> 15.4 ms; to be checked between real PCs)
- [x] What a frame costs each PC, in the F line and in online.log, and the graphics device in
  the log
- [ ] 60 fps with four players on a slower PC: every PC runs four consoles on one core (15.4 ms
  a frame in rollback, 10.4 in delay-sync on a Ryzen 9 5900HS). Next: a cheaper per-frame save
  in rollback (about 5 ms of it), or delay-sync rooms with a delay controller

## 3. Release

- [x] European (B8KP) port: EU ROM recompiled with zero dispatch misses, tests pass, widescreen hooks remapped to EU addresses
- [x] Windows build: installer and zip on GitHub Releases
- [x] Automatic updates, checked and verified each time the menu opens: installed copies run the installer, portable copies swap their own files
- [x] The player chooses whether updates install by themselves or wait for their OK (Options > Game)
- [ ] Automatic Windows release from a version tag (`.github/workflows/release.yml`, on a
  self-hosted runner that has the ROM; written, no run has finished yet)
- [x] Windows check on GitHub for every change: KAMO compiles around an empty game, and its package
  starts without the build tools
- [x] Windows build with MSYS2's UCRT64 toolchain, in place of the one MSYS2 has been retiring since
  March 2026: the same recompiled code, and every test passes
- [x] RecompLauncher support (`recomplauncher.json` in the zip)
- [ ] RecompLauncher's four support rows: Easy Setup, Straight to Game (`--play`), Game Settings and
  Cloud Saves (in the manifest since 1.2.3; to be checked with the launcher itself).
  Cloud saves on Android need RecompLauncher's save door in the app (not done)
- [ ] RecompLauncher fixes, to be checked with the launcher itself: the menu finds its art, fonts and
  HQ filters next to KAMO.exe, and the game uses the keys and gamepad buttons kept in the data folder
- [ ] Android: the app starts in its own files folder with the menu's assets and an OpenGL ES 2 menu
  sized for a phone (written; the published 1.0.0 APK lacks all of it; to be built and played on a
  device). HQ2x-HQ4x are not offered there yet
- [ ] Updates on Android: KAMO downloads a release's `KAMO-EU-<version>-Android.apk`, checks it and
  hands it to Android, which asks the player (written; to be tried on a device with two signed APKs)
- [x] Android check on GitHub for every change: the app compiles around an empty game and opens its
  menu on an emulator
- [ ] macOS and Linux builds (the code, `tools/kamo_*.sh` and the build steps are in; not yet
  built or played on either system)
- [ ] Updates on macOS and Linux (they do not check yet; new versions come from Releases)
- [ ] 1.0
