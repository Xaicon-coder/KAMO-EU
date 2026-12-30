# KAMO-EU: notes for Claude Code

**Goal:** a native PC (and Android) version of Kirby & The Amazing Mirror (Europe, B8KP) with online co-op
for up to four players: a static recompilation on GBARecomp, in C++20 with CMake.
Project overview: `docs/PROGETTO.md` (not in the repository as of 2026-12-29; the maintainer adds it).
Current state: `docs/passaggio/STATO.md`. Before working on an area, read its file in `docs/passaggio/`.

## Structure
- `recomp/`: KAMO's own code (`src/`), `game.toml` (EU configuration; `game.us.toml` is reference only),
  `patches/`, `tests/`, `package/` (installer, RecompLauncher manifest).
- `external/`: vendored GBARecomp (with recomp-net) and recomp-ui. `android/`: the app. `tools/`: scripts.
- `docs/ROADMAP.md`, `docs/MULTIPLAYER.md`; `.claude/issues/`: investigations, read before touching that area.
- `generated/`, `local/`, `build-*/`, `dist/`: local only, git-ignored.

## Build and test (setup: `recomp/README.md`, `CONTRIBUTING.md`)
- Windows needs MSYS2 UCRT64. First build: `tools/kamo_build.ps1 -Rom <rom>`; then without `-Rom`.
  At most `-j6`, 64 codegen shards. Without the ROM: `-Stub` (compile check, cannot play).
- Test: `tools/kamo_test.ps1` (ROM path in `local/rom.ini`; `-Only boot,link4` for some). All 8 must pass
  before a code commit. Never run two suites at once: `peers4` uses fixed ports.
- Package: `tools/kamo_package.ps1`, then `tools/kamo_check_package.ps1 -Zip <zip>`.
- Linux, macOS: the `.sh` scripts, bash 3.2-compatible. Android: `android/README.md`.
- Menu texts: `python tools/kamo_check_texts.py`. Every text needs en, es, it, fr and de.

## Rules
- **Never commit game content:** ROMs, BIOS, saves, states, assets or screenshots of the game, code generated
  from the ROM. No keys, passwords or personal data either. Check `git status` before every commit.
- Ask the maintainer before copying code from another project; credit it in `THIRD_PARTY_NOTICES.md` and README.
- A change in `external/` needs its patch in `recomp/patches/` in the same commit (next: `gbarecomp-0028`).
- Netplay refuses the interpreter: add missed code to `recomp/game.toml` and regenerate
  (`tools/kamo_find_functions.py`). The generated `tools/kamo_test_inputs/` follow `kamo_test.ps1`.
- Before releasing a netplay change: a real two-window match when possible, and three players locally with
  `.claude/issues/three-player-online/test3p.ps1`.
- `main` changes only through pull requests; the maintainer decides merges and releases. One heavy build at a time.
- Code, comments, commits and docs in English, short; only `docs/passaggio/` is in Italian. Update the roadmap.
