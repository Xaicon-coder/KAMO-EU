# Contributing to KAMO

Thanks for helping! This page covers setup, testing and the rules every change follows. Be kind:
see the [code of conduct](CODE_OF_CONDUCT.md). Report security problems privately
([SECURITY.md](SECURITY.md)).

## Ways to help

You don't have to write code:

- **Play and report.** Play the whole game (#10), or check one of the features in #37 that are
  built but nobody has checked yet (a real gamepad, the image filters, a laptop with two graphics
  cards, online between real PCs). Tick the box or open a bug report with what you saw.
- **Linux and macOS.** Build and play on either one (#8).
- **Code.** Issues labelled
  [good first issue](https://github.com/Xaicon-coder/KAMO-EU/labels/good%20first%20issue) are
  a good start; [#38](https://github.com/Xaicon-coder/KAMO-EU/issues/38) lists what 1.0 needs.
  Say in the issue that you are taking it, so two people don't do the same work.
- **Questions and match-ups** go to [Discussions](https://github.com/Xaicon-coder/KAMO-EU/discussions),
  not issues.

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
memory runs low (the generated code needs about 2 GB per compile job).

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
| `net-delay`, `net-rollback` | Two networked peers with 40 ms latency end with identical state |
| `subgames` | Four consoles play each multiplayer sub-game |
| `peers4` | Four real `KAMO.exe` peers over loopback save identical paired archives |

All runs are windowless and muted; their output stays outside the repository. Every console
boots without a BIOS, as players run it.

## Releases

Bump the version in `project()` of `recomp/CMakeLists.txt`, build, run the tests, then
`tools/kamo_package.ps1` (needs Inno Setup 6). Attach the installer, the zip and
`SHA256SUMS.txt` to the GitHub release: installed copies update from the latest release's
`KAMO-EU-Setup-<version>.exe`. On Linux and macOS, `tools/kamo_package.sh` writes
`KAMO-EU-<version>-<OS>-<arch>.tar.gz` and `SHA256SUMS-<OS>-<arch>.txt`.

### Automatic Windows release

`.github/workflows/release.yml` does all of the above when a version tag is pushed:

```powershell
git tag v0.7.0      # must match the version in recomp/CMakeLists.txt
git push origin v0.7.0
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

Both live under `external/` in this repository (vendored so the project builds as-is). KAMO's few
changes to them live as patches in `recomp/patches/`
(`gbarecomp-NNNN-*.patch`, `recomp-ui-NNNN-*.patch`, and `recomp-net-NNNN-*.patch` for
GBARecomp's own recomp-net copy) and are applied to the checkouts when CMake configures
`recomp/` if they are not already applied.
Keep them small, and prefer proposing the change upstream.

## Pull requests

- One topic per pull request, with a short description of what changed and how you tested it
  (the pull request template asks for it).
- Run `tools/kamo_test.ps1` before sending; include the results.
- Update `docs/ROADMAP.md` when a roadmap item changes.
- `main` only changes through pull requests: each needs the **Checks** workflow to pass and a
  maintainer's approval. Checks run on GitHub's machines without the ROM. They confirm the
  change adds no game content or secrets, that every patch in `recomp/patches/` still applies,
  and that the tool scripts parse. They cannot run the game, so your local test results are what
  shows it works.
- Maintainers review when they can. A small, focused pull request gets reviewed sooner.
