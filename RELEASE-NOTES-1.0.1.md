# KAMO-EU 1.0.1

Bug fixes. Your save and settings from 1.0.0 are kept. Everyone in an online room needs the same
version, and `--continue-online` only resumes matches saved with this one: finish older ones in 1.0.0.

## Fixed

- Windows: KAMO starts on PCs without SDL3. The 1.0.0 download lacked `SDL3.dll` and stopped with
  "Failed loading SDL3 library".
- RecompLauncher: the game uses the keys and gamepad buttons chosen in the menu, and the menu finds
  its art, fonts and HQ2x-HQ4x filters.
- Private rooms: the password window stays with its room when the room list refreshes.
- Settings, keys and the ROM path are no longer damaged if KAMO closes while saving them.
- A portable update that cannot be completed puts the previous files back.
- `KAMO_LANG` (`en`, `es` or `it`) overrides KAMO's language; two missing Italian texts added.
- The Windows zip unpacks correctly with every unzip program.

You need your own dump of Kirby & The Amazing Mirror (Europe) (B8KP). No BIOS is needed.
