# Area: Android

## Obiettivo

L'app KAMO-EU per telefoni a 64 bit con Android 9 o successivo, con il gioco completo e gli aggiornamenti dalle release.

## Stato

- L'APK 1.2.2 firmato è nella release. La 1.2.0 è stata la prima con la chiave di firma attuale.
- Su emulatore x86_64, con la 1.2.0 e il gioco vero: menu, avvio della partita, menu di gioco, ritorno al menu e rientro
  dall'icona funzionano (PR 10).
- A ogni modifica GitHub compila l'app con un gioco vuoto e la apre su un emulatore: verde su `main`.
- **Non verificato:** telefono vero (fluidità, audio, comandi, salvataggi); APK 1.2.1 e 1.2.2 avviati; controller;
  aggiornamento da un APK all'altro; partita online con un PC.

### Limiti noti

- Mancano i filtri HQ2x-HQ4x, quindi i livelli si fermano a Bilanciata.
- La prima schermata è solo in inglese e "Torna al menu principale" porta lì: premere Play.
- L'app 1.0.0 va disinstallata prima, e così si perde il suo salvataggio: la sua chiave di firma non è stata trovata.

## File coinvolti

- `android/` (`app/build.gradle`, `KamoAndroid.java`, `InstallResult.java`, `AndroidManifest.xml`), `android/README.md`
- `recomp/src/kamo_android.*`, `kamo_performance_android.c`, `kamo_update.*`
- `tools/kamo_sign_android.ps1`, `tools/kamo_check_android.sh`; job `android-stub-build` in `.github/workflows/checks.yml`
- `recomp/patches/gbarecomp-0027-half-frames-device-text.patch`

## Prossimo passo

Provare la 1.2.2 su un telefono vero: prova delle prestazioni, una partita, audio, tasti a schermo, uscita e rientro
dall'icona, salvataggio e riapertura. Annotare il modello del telefono e l'esito.

## Cosa significa "finito"

- Le prove qui sopra sono riuscite su almeno un telefono vero.
- Un aggiornamento tra due APK pubblicati è riuscito dall'app, senza perdere il salvataggio.
- README, note di rilascio e [roadmap](../ROADMAP.md) non segnano più Android come non provato.

## Decisioni già prese

- L'APK si compila solo sul PC che ha la ROM: il codice generato non ne esce.
- Ogni APK pubblico usa la stessa chiave. Chiave e password restano al maintainer, mai nel repository o in chat; la
  password si digita solo nella finestra di `kamo_sign_android.ps1`.
- La versione in `android/app/build.gradle` è uguale a quella di `recomp/CMakeLists.txt`, e `versionCode` cresce sempre.
- Il 24/12 il maintainer ha scelto di pubblicare l'APK prima della prova su un telefono e di correggere dopo gli
  eventuali problemi. Per questo l'app resta indicata come sperimentale.
- Android chiede sempre conferma prima di installare; con i dati mobili KAMO chiede prima di scaricare.
