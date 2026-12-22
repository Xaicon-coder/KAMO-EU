# KAMO-EU Android build

Build the public Android APK only through the GBARecomp shared template.

Requirements:
- JDK 17
- Android SDK API 35
- NDK 27.1.12297006
- Gradle 8.11.1
- Java 17

Public build:

```powershell
cd android
.\gradlew.bat assembleRelease
```

Never place ROM, BIOS or save files in this repository or the public APK.
The private test build embeds a verified ROM only with:

```powershell
.\gradlew.bat assembleDebug -PprivateRom=<EU-ROM-path>
```
