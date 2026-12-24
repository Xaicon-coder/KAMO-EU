# Contributing to KAMO

Thanks for helping! This page covers setup, testing and the rules every change follows. Be kind:
see the [code of conduct](CODE_OF_CONDUCT.md). Report security problems privately
([SECURITY.md](SECURITY.md)).

## Ways to help

You don't have to write code:

- **Play and report.** Play the whole game, or check one of the features that are built but nobody
  has checked yet (a real gamepad, the image filters, a laptop with two graphics cards, online
  between real PCs): they are the open boxes marked "to be checked" in the
  [roadmap](docs/ROADMAP.md). Open an issue with what you saw, also when it works.
- **Translations.** French and German need a native speaker's eye: `recomp/src/kamo_language_fr.cpp`
  and `kamo_language_de.cpp`. `python tools/kamo_check_texts.py` checks that no text is missing.
- **Linux, macOS and Android.** Build and play on any of them.
- **Code.** Pick an open box in the roadmap and say in an
  [issue](https://github.com/Xaicon-coder/KAMO-EU/issues) that you are taking it, so two people
  don't do the same work.
- **Questions** go in an [issue](https://github.com/Xaicon-coder/KAMO-EU/issues/new/choose) too
  (choose "Question").

Problems that the original USA KAMO has as well may already be known in
[its issues](https://github.com/OmegaElMegadivo/KAMO/issues).

## Ground rules

- **No game content in the repository:** no ROMs, BIOS files, saves, save states, extracted
  assets, screenshots of the game, or code generated from the ROM. Pull requests that include any
  will be closed.
- Don't copy code from other projects without asking first in an issue. Approved reuse is
  credited in `THIRD_PARTY_NOTICES.md`.
- Code, comments, commit messages and docs are in English.

## Setup

Follow [`recomp/README.md`](recomp/README.md): it builds the recompiler, recompiles your own ROM
into the git-ignored `generated/` folder, and builds `KAMO.exe`. Keep your ROM outside the
repository, or inside `local/` (git-ignored). No BIOS is needed.

On Windows, `tools/kamo_build.ps1` builds `KAMO` and `KAMOViewProbe` and stops the build if free
memory runs low (the generated code needs about 2 GB per compile job). With `-Stub` it compiles
KAMO without a ROM, around an empty game that cannot play: enough to see that a change builds.

What to expect: the recompiler writes about 850 MB of C++ into `generated/`, and the first build
of it takes 15-30 minutes with 4-6 compile jobs (16 GB of RAM is enough at `-Jobs 4`; use fewer
with less). Later builds only recompile what changed. Changes to KAMO's menu (`recomp/src/`)
rebuild in a minute or two. On Linux and macOS,
`tools/kamo_build.sh` does the same (`--rom <file>` recompiles your ROM first).

## Tests

Put the path of your ROM in `local/rom.ini` (`path = ...`), then:

```powershell
.\tools\kamo_test.ps1            # all tests
.\tools\kamo_test.ps1 -Only boot,link4
```

On Linux and macOS: `tools/kamo_test.sh` (`--only boot,link4`).

| Test | Checks |
|---|---|
| `boot` | The game boots headless through recompiled code |
| `link2`, `link4` | 2 and 4 linked consoles reach co-op with scripted input |
| `menus` | Four consoles wait on different pages of the game's menus |
| `net-delay`, `net-rollback` | Two networked peers with 40 ms latency end with identical state |
| `subgames` | Four consoles play each multiplayer sub-game |
| `peers4` | Four real `KAMO.exe` peers over loopback save identical paired archives |

All runs are windowless and muted; their output stays outside the repository. Every console
boots without a BIOS, as players run it.

## Releases

Bump the version in `project()` of `recomp/CMakeLists.txt`, build, run the tests, then
`tools/kamo_package.ps1` (needs Inno Setup 6) and `tools/kamo_check_package.ps1 -Zip <the zip>`,
which starts the packaged KAMO without the build tools' DLLs. Attach the installer, the zip and
`SHA256SUMS.txt` to the GitHub release: installed copies update from the latest release's
`KAMO-EU-Setup-<version>.exe`. On Linux and macOS, `tools/kamo_package.sh` writes
`KAMO-EU-<version>-<OS>-<arch>.tar.gz` and `SHA256SUMS-<OS>-<arch>.txt`.

### Automatic Windows release

`.github/workflows/release.yml` does all of the above when a version tag is pushed:

```powershell
git tag v1.0.0      # must match the version in recomp/CMakeLists.txt
git push origin v1.0.0
```

It checks out the tag, recompiles the ROM, builds from scratch, runs every test, packages, and
publishes the release with generated notes (edit them afterwards). A failed test publishes
nothing. Running it by hand from the Actions tab makes a draft release by default.

The game cannot be built without the ROM, so the workflow runs on a self-hosted runner, never on
GitHub's machines. One-time setup, by a repository admin, on a Windows PC with everything in
[`recomp/README.md`](recomp/README.md) plus Inno Setup 6 and the GitHub CLI:

1. Settings > Actions > Runners > New self-hosted runner; add the label `kamo`. Install it in a
   short path outside any synced folder and run it under your own user account.
2. Set the environment variable `KAMO_ROM` on that PC to the path of the ROM, then restart the
   runner.
3. Settings > Actions > General: require approval for workflows from all outside collaborators.
   The release workflow only starts from a tag or by hand, never from a pull request; keep it so.

## Changes to GBARecomp and recomp-ui

Both live under `external/` in this repository (vendored so the project builds as-is), with KAMO's
few changes already in them. Every change is also a patch in `recomp/patches/`
(`gbarecomp-NNNN-*.patch`, `recomp-ui-NNNN-*.patch`, and `recomp-net-NNNN-*.patch` for
GBARecomp's own recomp-net copy), so a newer upstream version can take them again: CMake applies
the ones that are missing when it configures `recomp/`. To change something there, commit the new
patch and the changed file together. Keep patches small, and prefer proposing the change upstream.

## Pull requests

- One topic per pull request, with a short description of what changed and how you tested it
  (the pull request template asks for it).
- Run `tools/kamo_test.ps1` before sending; include the results.
- Update `docs/ROADMAP.md` when a roadmap item changes.
- `main` only changes through pull requests: each needs the **Checks** workflow to pass and a
  maintainer's approval. Checks run on GitHub's machines without the ROM. They confirm that the
  change adds no game content or secrets, that every patch in `recomp/patches/` still applies,
  that the tool scripts parse, that no translation is missing, and that KAMO compiles and packages
  around an empty game on Linux and Windows; on Windows the package must also start without the
  build tools. They cannot run the game, so your local test results are what shows it works.
- Maintainers review when they can. A small, focused pull request gets reviewed sooner.
