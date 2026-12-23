# KAMO-EU Android build

Build the public Android APK only through the GBARecomp shared template.

Requirements:
- JDK 17
- Android SDK API 35
- NDK 27.1.12297006
- Gradle 8.11.1

Public build:

```powershell
cd android
.\gradlew.bat assembleRelease
```

CMake looks for Python 3 by itself; add `-Ppython=<path>` if it does not find it. After changing the
menu's art or fonts, raise `payloadVersion` in `app/build.gradle`: an updated app copies them again
only then.

Never place ROM, BIOS or save files in this repository or the public APK.
The private test build embeds a verified ROM only with:

```powershell
.\gradlew.bat assembleDebug -PprivateRom=<EU-ROM-path>
```
