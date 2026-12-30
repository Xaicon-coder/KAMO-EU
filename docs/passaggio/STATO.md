# Stato di KAMO-EU al 29 dicembre 2026

Fotografia per passare a chat separate, una per area. `main` è a `6dfbe8c`, versione 1.2.2.

**Come leggere le prove.** Per scrivere questi file sono stati riletti il repository, le pull request, le release
e gli esiti dei controlli su GitHub. I test con la ROM **non** sono stati rifatti: gli esiti sono quelli riportati
nelle pull request e nelle conversazioni di lavoro. "Non verificato" indica ciò che nessuna di queste fonti conferma.

| Area | File |
|---|---|
| Gioco: codice ricompilato, copertura, widescreen | [gioco.md](gioco.md) |
| Menu, grafica, controller e lingue | [interfaccia.md](interfaccia.md) |
| Grafica HD/4K e prestazioni (roadmap) | [grafica.md](grafica.md) |
| Gioco online e LAN | [online.md](online.md) |
| App Android | [android.md](android.md) |
| Compilazione, pacchetti, release, aggiornamenti, RecompLauncher | [pubblicazione.md](pubblicazione.md) |

## Funziona ed è provato

| Cosa | Prova |
|---|---|
| Gioco e consolle collegate su Windows | 8 test su 8 con la ROM a `0188509`, stesso contenuto di `main` (PR 13): `boot`, `link2`, `link4`, `menus`, `subgames`, `net-delay`, `net-rollback`, `peers4` |
| Compilazione senza ROM su Linux, Windows e Android | Controlli GitHub verdi su `main` a `6dfbe8c` |
| Pacchetto zip Windows 1.2.2 | `kamo_check_package.ps1` superato (PR 13) |
| Release 1.2.2 | Pubblica con installer, zip, APK e `SHA256SUMS.txt`; file riscaricati e uguali agli originali |
| Aggiornamento automatico della copia portatile | Provato da 1.0.1 a 1.1.0 e da 1.1.0 a 1.1.1 |
| Avvio veloce con un dispositivo USB che non risponde | Menu in 1,3 s invece di quasi un minuto (PR 9) |
| Con RecompLauncher i vecchi salvataggi non vengono copiati | Simulato impostando `RECOMPLAUNCHER_DATA` (PR 13) |
| Gioco vero su Android | Solo su emulatore x86_64, con la 1.2.0 (PR 10) |

## Non provato

- App Android su un telefono vero. Gli APK 1.2.1 e 1.2.2 non sono stati avviati nemmeno su emulatore.
- Partita online tra dispositivi separati con una versione dalla 1.1.0 in poi, e in 3-4 giocatori tra PC veri.
- Controller vero: all'avvio, collegato dopo e durante una partita online.
- Installer Windows: viene creato, ma non è mai stato eseguito nelle prove dalla 1.1.0 in poi. Non provati quindi
  l'aggiornamento tramite installer e il blocco sulle versioni di Windows precedenti alla 10.
- KAMO avviato da RecompLauncher.
- Livello grafico "Leggera" su un PC davvero lento.
- Tutto il gioco dall'inizio alla fine, da soli e online, boss compresi.
- Compilazione con la ROM e gioco su macOS e Linux.
- Francese e tedesco riletti da madrelingua.

Le caselle aperte di [ROADMAP.md](../ROADMAP.md) danno il dettaglio.

## Problemi aperti

1. **Avviso antivirus non identificato.** Il 28/12 è stato segnalato un avviso senza nome del file, della minaccia
   o del programma. ClamAV non ha rilevato nulla nella 1.2.1; Microsoft Defender e VirusTotal non sono stati provati.
   La 1.2.2 non risulta controllata: non verificato.
2. **RecompLauncher.** Richiesta di inserimento inviata il 29/12, in attesa di risposta.
3. **`release.yml` non è mai arrivato in fondo.** Serve un runner proprio con la ROM. Ogni tag `v…` mette in coda
   un'esecuzione, finora annullata a mano.
4. **L'APK della 1.0.0 è ancora scaricabile**, anche se il README lo sconsiglia.
5. **Vecchi APK nella cronologia git** (circa 47 MB, commit `b70564d` e `9ab4872`). Toglierli riscrive la storia pubblica.
6. **`docs/PROGETTO.md` non esiste** nel repository, in nessun ramo; `CLAUDE.md` vi rimanda già.
7. **Documenti da riallineare.** Il README dice che le stanze LAN non sono state giocate in una partita vera, la roadmap
   dice di sì. Tra gli argomenti del repository c'è ancora `beta`. Gli agenti in `.claude/agents/` contengono un
   percorso locale non valido ed elencano una suite di test vecchia.
8. **Prove ereditate.** Le voci "tra PC veri" della roadmap erano già nel primo commit europeo (`ac780db`): vengono
   dal KAMO americano. Che valgano per la versione europea: non verificato.

## Compilazioni e controlli falliti

Nessun fallimento aperto. Fonte: storico di GitHub Actions; i fallimenti sono tutti seguiti da un esito verde.

| Quando | Dove | Perché | Come si è risolto |
|---|---|---|---|
| 21/12 | `main`, `ac780db`, `dcb4647`, `ac913eb` | Il controllo riapplicava patch già presenti in `external/gbarecomp` | `989d73b` |
| 21/12 | `main`, `b70564d`, `9ab4872` | APK da 47 MB nel repository, oltre il limite di 5 MB | `647653a` |
| 24/12 | PR 8, `86f5d64` | CMake 3.30.3 mancava nell'SDK Android | `cb87599` |
| 24/12 | PR 8, `cb87599` | La prova sull'emulatore è scaduta: lo script non trovava il dispositivo virtuale | `cd93c4d` |
| 24/12 | PR 8, `cd93c4d` | Il programma della prova prestazioni non trovava `libc++_shared.so` | `1aa59c3` |
| 24/12 | PR 8, `1aa59c3` e `e70f740` | Il gioco non partiva su Android: argomento `--no-launcher` rifiutato. Per `1aa59c3` la causa è dedotta dalle correzioni successive | `212c2ed` |
| 24/12 | PR 8, `b19416c` | Il menu cercava gli aggiornamenti prima che la rete dell'emulatore fosse pronta | `9accdab` |

- Le esecuzioni di `Release` (`v1.0.0`-`v1.2.2`) risultano annullate, non fallite: nessun runner le ha prese.
- Test con la ROM: `peers4` è fallito una volta durante la 1.2.0. Causa e correzione in [online.md](online.md).

## Rami e pull request

- **Pull request aperte:** nessuna, a parte quella che aggiunge questi file. Le PR 1-13 sono unite.
- **Issue aperte:** nessuna.
- **Rami su GitHub:** nessuno contiene commit che mancano a `main`. Restano `build/windows-ucrt64`,
  `chore/ucrt64-verified`, `claude/inspiring-davinci-aydno7`, `claude/project-thread-8t15fa`,
  `claude/project-thread-kcv6fq`, `claude/project-thread-ugu14f` e `feat/french-german-windows-check`.
- **Copie locali del maintainer:** controllate in sola lettura il 29/12. Nessuna modifica in sospeso, nessuno stash,
  nessun commit assente da GitHub, nessuna compilazione in corso.
- Per nuovi lavori partire da `origin/main` aggiornato, con un ramo per argomento.

## Decisioni che valgono per tutte le aree

- Unioni e pubblicazioni le decide il maintainer. Il via libera dato il 24/12 riguardava quel lavoro: nelle nuove chat
  va chiesto di nuovo.
- Mai ROM, salvataggi, immagini del gioco o codice generato su GitHub.
- Una sola compilazione pesante alla volta, anche con più chat aperte.
- Ogni area lavora sul proprio ramo. I numeri delle patch si concordano: il prossimo di gbarecomp è `0028`.
- La cronologia git non si riscrive senza un sì esplicito a quella operazione.
