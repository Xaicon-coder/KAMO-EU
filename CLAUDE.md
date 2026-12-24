# KAMO — notes for Claude Code

Native PC version of Kirby & The Amazing Mirror (Europe, B8KP) with online co-op for up to four players.
Static recompilation on GBARecomp, C++20, CMake, MSYS2 UCRT64. Start with `README.md`,
`docs/MULTIPLAYER.md` and `docs/ROADMAP.md`; setup and testing are in `CONTRIBUTING.md`.
`recomp/game.toml` is the European configuration (EU addresses, widescreen hooks, `code_copy`);
`recomp/game.us.toml` keeps the original USA configuration for reference only.

## Hard rules

- **No game content in the repository, ever:** no ROMs, BIOS files, saves, save states,
  extracted assets, screenshots of the game, or code generated from the ROM. `generated/`,
  `local/` and `build/` are git-ignored; check `git status` before every commit.
- **Ask the maintainer before copying code from another project**, even permissively licensed
  code. Credit approved reuse in `THIRD_PARTY_NOTICES.md` and the README credits.
- Code, comments, commit messages and docs are in English. Keep public docs short and about KAMO.

## How KAMO is built

- The game is a static recompilation on GBARecomp (vendored in `external/gbarecomp`, PolyForm
  Noncommercial); the lobby backend and in-game menu are recomp-ui (`external/recomp-ui`, MIT). KAMO's own
  code is `recomp/` (host, `game.toml`, patches, package files) and `tools/`.
- Generated game code lives in the git-ignored `generated/`; see `recomp/README.md`. KAMO links no
  BIOS: consoles boot straight into the cartridge and BIOS calls are serviced natively
  (patch `gbarecomp-0002-native-bios.patch`), in single player and netplay.
- KAMO's own menu (ROM setup, Play alone / online, Options, updates) is `recomp/src/kamo_*.cpp`,
  drawn with recomp-ui's Dear ImGui; online rooms use recomp-ui's lobby backend.
- KAMO's changes to GBARecomp, recomp-net and recomp-ui are patches in `recomp/patches/`; the
  vendored copies already have them, and CMake applies the missing ones when it configures. Never
  change `external/` without adding the matching patch in the same commit.
- KAMO's texts are in English and Spanish where they are used, and in `recomp/src/kamo_language*.cpp`
  for Italian, French and German: `python tools/kamo_check_texts.py` finds the missing ones.
- Netplay is GBARecomp's whole-session netplay: every peer runs all linked consoles, only input
  crosses the network. It refuses the interpreter fallback, so add code the recompiler missed to
  `recomp/game.toml` (`[[extra_func]]`, `[[code_copy]]`) and regenerate.
- The generated code is large: compile with 64 codegen shards and at most `-j6`
  (`tools/kamo_build.ps1` has a RAM watchdog).

## Workflow

- Build: `tools/kamo_build.ps1`. Test: `tools/kamo_test.ps1` (ROM path in `local/rom.ini`);
  every test must pass before committing. Package: `tools/kamo_package.ps1` (Inno Setup 6), then
  `tools/kamo_check_package.ps1`. Without the ROM: `kamo_build.ps1 -Stub` (compile check only).
- Linux and macOS: `tools/kamo_build.sh`, `kamo_test.sh`, `kamo_package.sh` (keep them bash
  3.2-compatible). `tools/kamo_test_inputs/` holds the sub-game scripts `kamo_test.ps1` writes;
  regenerate them when that script changes.
- Multiplayer changes: also check a real two-window match when possible.
- Keep `docs/ROADMAP.md` up to date.
- Open issues with their investigation are in `.claude/issues/` (read before touching that area).
  Online rooms of 3–4 players: test locally with `.claude/issues/three-player-online/test3p.ps1`
  before releasing any netplay change.
- `CLAUDE.local.md` (git-ignored) holds personal preferences of whoever is working locally.
