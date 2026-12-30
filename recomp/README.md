# KAMO on GBARecomp

This folder builds KAMO as a static recompilation on the
[GBARecomp](https://github.com/mstan/gbarecomp) runtime (vendored in `external/gbarecomp`).
The game's machine code is translated to C++ from your own ROM; the result runs natively,
with no CPU interpreter.

Nothing generated from the ROM is ever committed: `generated/` and `build-*/` are git-ignored.
No BIOS is needed: the runtime boots the cartridge directly and services the BIOS calls natively,
in single player and online (`KAMO_WITH_BIOS=ON` links a recompiled retail BIOS instead, for
development only).

## Requirements (Windows)

- Python 3.11+
- [MSYS2](https://www.msys2.org) in `C:\msys64`, with the UCRT64 toolchain:
  `pacman -S --needed mingw-w64-ucrt-x86_64-{toolchain,cmake,ninja,SDL2,zlib}`
- Your own dump of Kirby & The Amazing Mirror (Europe) (En,Fr,De,Es,It), SHA-1 `6f478a455383a2a12378f292581dfd7300300700`

## Requirements (Linux)

- Debian/Ubuntu: `sudo apt install build-essential cmake ninja-build git python3 libsdl2-dev zlib1g-dev libgl-dev`
  (other distributions: the same tools and the SDL2, zlib and OpenGL development packages)
- To run KAMO: the system's SDL2 (`libsdl2-2.0-0`), and zenity or kdialog for the ROM picker
  (without one, start once with `./KAMO --use-rom <kirby.gba>`)
- Your own dump of the game, as above

## Requirements (macOS)

- The Xcode Command Line Tools (`xcode-select --install`), which bring git and Python 3
- [Homebrew](https://brew.sh): `brew install cmake ninja sdl2`
- Your own dump of the game, as above

## Build

From the repository root, with `C:\msys64\ucrt64\bin` first on `PATH`:

```powershell
# 1. The recompiler
cmake -S external/gbarecomp -B build-gbarecomp -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-gbarecomp --target gba_recompile

# 2. Recompile the game (local output only)
python external/gbarecomp/tools/cli.py build --rom <kirby.gba> --output generated/b8kp --config recomp/game.toml --codegen-shards 64

# 3. The game
cmake -S recomp -B build-recomp -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-recomp --target KAMO -j 6   # the generated code needs ~2 GB RAM per job
```

`tools/cli.py` looks for the recompiler at
`external/gbarecomp/build/cli-release/core/Release/gba_recompile.exe`; copy it there after step 1.

`tools/kamo_build.ps1 -Rom <kirby.gba>` runs the three steps with a RAM watchdog (later builds do
not need `-Rom`), and starts a build folder again if it was made with another compiler; without the
script, delete such a folder first. `tools/kamo_build.ps1 -Stub` only checks that KAMO compiles and
links, without a ROM (in `build-stub\`; that build cannot play).

## Build on Linux and macOS

From the repository root:

```sh
tools/kamo_build.sh --rom <kirby.gba>   # first time: the recompiler, the recompiled game, then KAMO
tools/kamo_build.sh                     # later builds (add --rom again after changing game.toml)
```

`tools/kamo_build.sh` runs the same three steps as above, in the same folders (`tools/cli.py`
finds the recompiler through `GBARECOMP_CORE`), and stops the build when available RAM runs low,
like `tools/kamo_build.ps1`: `--jobs` (default 6) and `--min-free-gb` (default 5); with 8 GB of
RAM use `--jobs 2 --min-free-gb 2`. `--stub` only checks that KAMO compiles and links, without a
ROM (in `build-stub/`; that build cannot play).

## Run

Start `KAMO.exe` (`./KAMO` on Linux and macOS) with no arguments to open KAMO's menu
(`recomp/src/kamo_frontend.cpp`): the first time it asks for the ROM, then offers Play alone,
Play online and Options. Settings are kept next to the executable in `kamo.ini`, `rom.cfg` and
`keybinds.ini`, or in the folder RecompLauncher passes in `RECOMPLAUNCHER_DATA`. `--play`
(RecompLauncher's Play button) starts the game without showing the menu; quitting opens it. The
settings listed in `package/recomplauncher.json` write `kamo.ini`; under the launcher the
graphics level there wins over the filter in the file. KAMO's texts
follow the system language or the one chosen in Options > Display; `KAMO_LANG=en`, `es`, `it`,
`fr` or `de` overrides both.
`--rom <kirby.gba>` (or `--no-menu`) boots straight into the game. `--stretch 1` stretches the
picture over the whole window or screen, alone and online (patch
`gbarecomp-0006-stretch-to-fill.patch`). The menu passes it when **Stretch to fill the screen**
is on in Options, and then also lets a single-player window be reshaped.
`--linear-filter 1` scales the picture smoothly; KAMO's own `--hqx 2|3|4` first enlarges it with
HQ2x-HQ4x (`gbarecomp-hqx.dll`, next to the executable). Options > Display and sound passes them.

## Online

**Play online** uses rooms on the public lobby server (recomp-ui's lobby backend): create one
(public, or private with a password) for two to four players, or join one from the list.
Everyone needs the same KAMO version and the same ROM; rooms of another version are shown but
cannot be joined. The host's input delay is chosen from the slowest ping, or set in Options.
After a saved match, **Options > Online** can copy each player's own console save to their
single-player save (on by default; command-line netplay never writes the `.sav`).

**LAN / Direct IP** rooms (the button at the bottom right of Play online) need no server or
sign-in. The host's UDP port (7777 or the next free one) carries the room and the match; PCs on
the same network list the room (UDP broadcast on port 48777), and anyone can join by typing the
host's address. Windows Firewall must let KAMO in on the host, and on every PC that lists rooms;
from outside the host's network, forward
that port to the host. See [`docs/MULTIPLAYER.md`](../docs/MULTIPLAYER.md).

### Direct IP from the command line (up to four players)

Everyone uses the same session number. Player 1 hosts; the others connect to player 1:

```powershell
# Player 1 (host)
KAMO.exe --rom <rom> --netplay-players 4 --netplay-seat 0 --netplay-session 123 --netplay-bind 0.0.0.0:7845
# Players 2-4 (seat 1, 2, 3)
KAMO.exe --rom <rom> --netplay-players 4 --netplay-seat 1 --netplay-session 123 --netplay-bind 0.0.0.0:7846 --netplay-peer <host-ip>:7845
```

Closing the game window asks every player to save the match together; the shared archive
goes to `netplay/session-<ID>.paired` (`--netplay-checkpoint` overrides it). To continue,
every player starts KAMO with `--continue-online` (the newest archive) or `--netplay-resume <file>`,
and a new session number. Rooms continue through the host's single-player save instead.

Three or four players use delay-sync by default, two players rollback. `--netplay-delay 2..20`
sets the input delay (default 6). Every player needs a build from the same sources and the
same ROM; the session refuses mismatches before the first frame.

## Testing linked play

`KAMOViewProbe` (built with `cmake --build build-recomp --target KAMOViewProbe`) runs 2-4
linked consoles headless from a button script. Each script line is
`<frame> <P1> <P2> [<P3> <P4>]` with GBA key masks (A=1 B=2 Select=4 Start=8 Right=16 Left=32
Up=64 Down=128 R=256 L=512); a line holds until the next one.

```powershell
# Cold boot four linked consoles for 6000 frames; writes <out>.state and a screenshot per seat
# ("none" in place of a BIOS file boots every console without one)
build-recomp/KAMOViewProbe.exe <rom> none cold <out> 4 6000 <script>
# Continue from that state as four networked peers with 40 ms latency / 10 ms jitter
python external/gbarecomp/tests/link/view_network_loopback.py build-recomp/KAMOViewProbe.exe `
  <rom> none <out>.state <dir> --inputs <script> --frames 1800 --widths 240,240,240,240
```

The second command passes only if all four peers finish with identical state. On Linux and
macOS the probe is `build-recomp/KAMOViewProbe` and Python is `python3`; `tools/kamo_test.sh`
runs the same test suite as `tools/kamo_test.ps1` there.

Code the game reaches but the recompiler missed is run by an interpreter fallback in
single player and logged to `recomp_master_misses_B8KP.toml.frag` next to the executable.
Review it, add genuine entries to `game.toml` and regenerate. Netplay refuses the fallback, so
linked play needs that coverage. `python tools/kamo_find_functions.py <rom>` finds functions the
recompiler missed by the pointers to them in the ROM (`--add` writes them to `game.toml`); it should
find none after recompiling.

## Packaging

`tools/kamo_package.ps1 -BuildDir build-recomp` writes to `dist/`: the `KAMO` folder, the
portable zip, the installer `KAMO-EU-Setup-<version>.exe` (Inno Setup 6, `recomp/package/kamo-setup.iss`)
and `SHA256SUMS.txt`. The package carries `gbarecomp-hqx.dll` with its complete LGPL source in
`third-party/hqx`. The version comes from `project()` in `recomp/CMakeLists.txt`. Publish the
installer and the zip with every release: copies of KAMO update themselves from the latest GitHub release
(`recomp/src/kamo_update.cpp`). Never include a ROM, BIOS, save or anything from `generated/`.

`tools/kamo_check_package.ps1 -Zip <the zip>` unpacks the zip in a new folder and runs
`KAMO.exe --check` there with only Windows on `PATH`: a DLL or an asset missing from the package
makes it fail. `--check` needs no ROM and opens no window. GitHub does the same with an empty game
on every change (`.github/workflows/checks.yml`).

On Linux and macOS, `tools/kamo_package.sh --build-dir build-recomp` writes the `KAMO` folder,
`KAMO-EU-<version>-<Linux|macOS>-<arch>.tar.gz` and `SHA256SUMS-<OS>-<arch>.txt` to `dist/`,
with the HQ2x-HQ4x library and its source as on Windows.
Linux packages use the system's SDL2 and need the build machine's glibc or newer, so build them
on the oldest distribution to support. macOS packages carry the Homebrew SDL libraries next to
`KAMO`, in a plain folder rather than an `.app` (KAMO keeps its assets and settings next to the
executable); they are signed ad hoc, not notarized.

## License

GBARecomp is distributed under the PolyForm Noncommercial License 1.0.0, so builds of KAMO
that include it may only be used and shared noncommercially. KAMO's own sources stay MIT.
