# KAMO-EU 1.2.0

Your saves and settings are kept. Everyone in an online room needs the same version, so update every
device before you play together. `--continue-online` only resumes matches saved with this version.

## Fixed

- **Online matches could stop by themselves**, for example when a player waited on the game's
  "One player / Multiplayer" menu, or in the first rooms. Over 500 functions of the game that only
  an indirect call reaches were missing from KAMO; they are all in now.

## New

- **Android app** (`KAMO-EU-1.2.0-Android.apk`), for 64-bit phones with Android 9 or later: the whole
  game with touch controls, KAMO's menu, the performance test and updates. Choose your ROM the first
  time you open it. Uninstall the 1.0.0 app before you install this one: Android does not accept it as
  an update. **That deletes the 1.0.0 app's save.**
- On Android, coming back to KAMO by its icon finds the game as you left it.

## Not yet checked, and known limits

- An online match between separate devices with this version.
- The whole game online, up to the last boss. If a match stops, tell us where in the
  [issues](https://github.com/Xaicon-coder/KAMO-EU/issues).
- One of our 23 automatic matches of four players on one PC stopped by itself. We could not make it
  happen again or find the cause; the network code is the same as in 1.1.1.
- The Android app has no HQ2x-HQ4x, its first screen is only in English, and "Back to main menu"
  goes to that screen: press Play to reach KAMO's menu.

You need your own dump of Kirby & The Amazing Mirror (Europe) (B8KP). No BIOS is needed.
