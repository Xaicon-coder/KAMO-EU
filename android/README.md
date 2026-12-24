# KAMO-EU Android build

Build the public Android APK only through the GBARecomp shared template.

Requirements:
- JDK 17
- Android SDK API 35
- NDK 27.1.12297006
- CMake 3.30.3 from the SDK (`cmake;3.30.3`)
- Gradle 8.11.1

Public build:

```powershell
cd android
.\gradlew.bat assembleRelease
```

CMake looks for Python 3 by itself; add `-Ppython=<path>` if it does not find it. After changing the
menu's art or fonts, raise `payloadVersion` in `app/build.gradle`: an updated app copies them again
only then.

The version in `app/build.gradle` must be the one in `recomp/CMakeLists.txt`; the build stops if they
differ. Raise `versionCode` too: Android installs no update with a lower one.

## Release

KAMO updates itself on Android only from a release asset named `KAMO-EU-<version>-Android.apk`, and
Android accepts it only if it is signed with the same key as the copy on the phone. So every public APK
needs the same release key, from the first one on. `assembleRelease` signs with this computer's debug
key: do not publish that APK. Sign it for the release from the repository's folder:

```powershell
tools\kamo_sign_android.ps1
```

It asks for the key's password in a window, never on the command line, and writes
`dist\KAMO-EU-<version>-Android.apk`. The first run creates the key, in
`Documents\KAMO-Android-key`. Keep a copy of that file and its password somewhere safe and never in the
repository: if either is lost, no copy of KAMO already installed can be updated.

## Compile check without a ROM

`-PkamoGenerated=<folder>` links another recompiled game; the `android-stub-build` job in
`.github/workflows/checks.yml` uses it with an empty one, then starts the app on an emulator with
`tools/kamo_check_android.sh`.

Never place ROM, BIOS or save files in this repository or the public APK.
The private test build embeds a verified ROM only with:

```powershell
.\gradlew.bat assembleDebug -PprivateRom=<EU-ROM-path>
```
