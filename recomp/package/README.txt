KAMO-EU = Kirby & The Amazing Mirror + Online (European version)
A native PC version of the European game (B8KP) with online co-op for up to four players.
https://github.com/Xaicon-coder/KAMO-EU

This is a stable European adaptation of the original USA KAMO project
(https://github.com/OmegaElMegadivo/KAMO) to the European ROM.
This is the first stable release; specific features such as true widescreen remain beta.

You need your own dump of Kirby & The Amazing Mirror (Europe) (En,Fr,De,Es,It) (.gba,
SHA-1 6f478a455383a2a12378f292581dfd7300300700). It is not included. No BIOS is needed.
On Windows: 64-bit Windows 10 or later.

Play
- With the installer: it asks for your ROM once, then opens KAMO-EU.
- With the zip: run KAMO.exe and choose your ROM the first time.
- On macOS and Linux: unpack the .tar.gz, run ./KAMO in the KAMO folder and choose your ROM the
  first time. Keep the folder where you can write: settings and online saves are kept in it.
  macOS: KAMO is not notarized; if macOS will not open it, run
  xattr -dr com.apple.quarantine KAMO   (in Terminal, on the KAMO folder).
  Linux: KAMO uses your system's SDL2 (libsdl2-2.0-0 on Debian/Ubuntu) and OpenGL 3. The ROM
  picker needs zenity or kdialog; without them, start once with ./KAMO --use-rom <your ROM>.
- Play alone, or Play online: sign in with Discord the first time, then create a room
  (public, or private with a password) or join one from the list. Everyone presses "I'm ready" and the host starts the match.
- Keys: arrows move, Z is A (jump), X is B, C / V are L / R, Enter is Start, Right Shift is
  Select. On a gamepad the d-pad or the left stick moves. Keys and gamepad buttons change in
  Options > Controls or in the game menu. With a gamepad, text fields open an on-screen
  keyboard. An unusual controller works once a gamecontrollerdb.txt with its mapping is placed
  next to KAMO.exe.
- In the game, F1 or Esc (click a stick on a gamepad) opens the game menu: display, sound,
  keyboard and gamepad buttons, save states and the shortcuts. Online the match keeps running while it is open; "Save and
  leave" there, or closing the window, saves the online match. The next match in a room
  goes on from the newest save.
- Your progress is one save, alone and online: if you host, an online match goes on from your
  single-player game and writes its progress back (Options > Online turns that off). Saves are
  in the "saves" folder next to KAMO.exe; uninstalling asks whether to delete them.
- Options (the same groups as the in-game menu, F1 / R3):
  - Display: language (English, Spanish, Italian, French, German), window size, full screen (windowed, borderless, exclusive), FPS.
  - Picture: graphics level (automatic, low, balanced, high, maximum); original, stretched to
    16:9, or widescreen at four distances (beta, single player); image filter (sharp pixels,
    smooth, HQ2x-HQ4x); half the frames, for a slow PC (single player); screen colors (vivid,
    GBA, GBA SP); scanlines.
  - Sound: volume (10% at first), enhanced audio.
  - Also: keyboard keys, online input delay and updates.
- On Windows a new copy tests your PC's speed for a few seconds after you choose the ROM, to pick
  the graphics level. You can skip it, or run it again in Options > Picture.
- Online problems: netplay\online.log and netplay\crash.log say what went wrong.

Updates
- KAMO checks for a new version when it opens and updates itself (Windows). To be asked first,
  set Options > Game > Updates to "Tell me and I decide".
  On macOS and Linux it does not check: download new versions from
  https://github.com/Xaicon-coder/KAMO-EU/releases
  Everyone in an online room needs the same version.

KAMO is an unofficial fan project, not affiliated with Nintendo or HAL Laboratory.
This build includes GBARecomp (PolyForm Noncommercial License 1.0.0): it may only be used and
shared for noncommercial purposes. License texts are in the "licenses" folder.
The HQ2x-HQ4x filters use hqx (LGPL-2.1-or-later) in the separate gbarecomp-hqx library, next to
KAMO. Its complete source is in the "third-party/hqx" folder; you may rebuild the library and
replace the file.
