# Area: pubblicazione

Compilazione, controlli GitHub, pacchetti, release, aggiornamenti e RecompLauncher.

## Obiettivo

Versioni ripetibili e controllate, che i giocatori installano e aggiornano senza problemi, anche da RecompLauncher.

## Stato

- Ultima release: 1.2.2, del 29/12. Windows si compila con UCRT64 dalla PR 4.
- Le release dalla 1.1.0 sono state create a mano dal PC che ha la ROM.
- Controlli GitHub verdi su `main`: contenuti vietati, patch, script, testi, test unitari e compilazioni senza ROM.
- La copia portatile si aggiorna da sola. "Avvisami e decido io" aspetta il clic: provato installando la 1.0.1 (PR 7).
- RecompLauncher: richiesta inviata il 29/12 con la 1.2.2, in coda per il controllo antivirus. Risposta attesa.
- **Non verificato:** installer e aggiornamento tramite installer; KAMO dentro RecompLauncher; KAMO.exe con Microsoft
  Defender o VirusTotal; `release.yml` completo; pacchetti macOS e Linux.

### Avviso antivirus del 28/12

Mancano nome del file, minaccia e programma che ha avvisato. Sulla 1.2.1 ClamAV non ha rilevato nulla in zip, installer e
APK; sei librerie esterne dello zip sono identiche ai pacchetti MSYS2. `KAMO.exe` e `gbarecomp-hqx.dll` non hanno una copia
ufficiale con cui confrontarli. Un falso positivo è solo un'ipotesi: i file Windows non hanno firma digitale.

## File coinvolti

- `recomp/CMakeLists.txt` (versione), `recomp/cmake/stage_windows_dlls.cmake`, `RELEASE-NOTES-*.md`
- `tools/kamo_build.*`, `kamo_test.*`, `kamo_package.*`, `kamo_check_package.ps1`
- `recomp/package/` (`kamo-setup.iss`, `recomplauncher.json`, `README.txt`), `recomp/src/kamo_update.*`
- `.github/workflows/checks.yml`, `release.yml`; `CONTRIBUTING.md`, sezione "Releases"

## Prossimo passo

Leggere la risposta di RecompLauncher. Se segnala un file, partire dal nome del file e della minaccia, che servono anche per
chiarire l'avviso del 28/12.

## Cosa significa "finito"

- KAMO-EU è nel catalogo di RecompLauncher, avviato e aggiornato da lì almeno una volta.
- Installazione e aggiornamento tramite installer provati su un PC o una macchina virtuale di prova.
- L'avviso antivirus è identificato e chiuso.
- È deciso se attivare un runner per `release.yml` o continuare a mano.

## Decisioni già prese

- Una release richiede il sì del maintainer. Prima: versione nuova, note, 8 test con la ROM e controllo del pacchetto.
- Ordine: pull request unita, tag su quel commit di `main`, file caricati, poi annullare l'esecuzione di `release.yml` rimasta
  in coda e riscaricare i file per confrontarli.
- KAMO richiede Windows 10 o successivo a 64 bit. Il pacchetto rifiuta le compilazioni non fatte con UCRT64.
- Non eseguire l'installer sul PC del maintainer: toccherebbe la copia di KAMO già installata.
- Tenere `recomplauncher.json` nello zip e i nomi `KAMO-EU-<versione>-Windows-x64.zip` e `KAMO-EU-<versione>-Android.apk`.
- Con RecompLauncher KAMO non copia vecchi salvataggi o impostazioni, come chiedono le sue regole.
- KAMO-EU deriva dal KAMO americano (licenza MIT) e lo dichiara. Il suo avviso di copyright deve restare.
- Senza una decisione esplicita non si tolgono l'APK della 1.0.0 né i vecchi APK dalla cronologia git.
