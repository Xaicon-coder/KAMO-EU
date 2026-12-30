# Area: grafica e prestazioni

Roadmap del 30 dicembre 2026, da approvare: **niente di quanto segue è ancora scritto nel codice.**

## Obiettivo

1. Immagine HD e 4K.
2. Gioco fluido sia al minimo su un PC o telefono debole, sia al massimo, occupando poco: processore, memoria, disco.

## Il limite sulle texture

I disegni del gioco sono di Nintendo. Non si possono distribuire né mettere nel repository: né gli originali, né
versioni ingrandite o ritoccate (anche con l'IA), né Kirby e i nemici ridisegnati da capo, perché restano personaggi
di Nintendo. Restano tre strade:

| Strada | Chi fa il lavoro | Cosa si ottiene | Costo |
|---|---|---|---|
| Ingrandimento calcolato mentre si gioca, dalla ROM del giocatore | la scheda grafica | bordi netti e puliti fino al 4K, in tutto il gioco; nessun dettaglio nuovo | medio |
| Pacchetti di texture messi dal giocatore in una cartella | chi crea il pacchetto | dettagli davvero nuovi, dove il pacchetto li ha | grande |
| Grafica tutta nostra: menu, cornici ai lati dello schermo | noi | si può includere e distribuire | piccolo o medio |

KAMO può dare il supporto ai pacchetti, non i pacchetti con i disegni del gioco.

## Cosa c'è oggi

- Il processore disegna l'immagine del gioco (240x160, fino a 384x216 in widescreen). La scheda grafica la ingrandisce
  soltanto.
- I filtri HQ2x-HQ4x li calcola il processore, al massimo a 960x640 (1536x864 in widescreen): un 4K vero non c'è.
  Su Android mancano.
- Livelli: Leggera, Bilanciata, Alta, Massima, Automatica (`recomp/src/kamo_graphics.*`, `kamo_performance.*`).
  Leggera disegna metà dei fotogrammi, ma solo giocando da soli.
- Il motore ha già un disegno su scheda grafica sperimentale (`hd_gpu_renderer.cpp`), spento. Serve ad altri giochi:
  qui è utile come base tecnica.

## Misure di partenza

KAMO 1.2.2 su Ryzen 7 7800X3D, primi 600 fotogrammi, senza finestra. Tempi: minimo di 4 prove, senza compilazioni in
corso. Un fotogramma dura 16,7 ms.

| Livello | Tempo per fotogramma | Memoria (picco) |
|---|---|---|
| Bilanciata (pixel nitidi) | 1,7 ms | 90 MB |
| Alta (HQ2x) | 3,0 ms | 157 MB |
| Massima (HQ4x) | 5,2 ms | 164 MB |

- I filtri HQ costano 1,3-3,5 ms e circa 65-75 MB in più.
- **Disco:** 207 MB installato, di cui 196 `KAMO.exe`; zip 79 MB, installer 52 MB, APK 56 MB. Il codice ricompilato è
  circa 158 dei 163 MB di codice del programma, ed è compilato con `-O3`.
- **Disco mentre si gioca:** giocando da soli KAMO registra sempre una "diagnosi" della partita in `diagnostics/replays`,
  circa 5 MB al minuto. Il tetto (256 MB per la parte principale) vale per una sola partita e le registrazioni delle
  partite precedenti non vengono mai cancellate: **la cartella cresce senza limite** (letto nel codice, `session.cpp`).
  Nel menu non c'è modo di spegnerla. Nella copia installata su questo PC: 11 MB per poco più di due minuti.
- **Online:** ogni PC fa girare le consolle di tutti. In 4 giocatori la roadmap riporta 15,4 ms su un Ryzen 9 5900HS:
  è il caso più pesante, molto più della grafica.
- **Non misurato:** PC debole, telefono vero, uso della scheda grafica, scene pesanti (boss), 4K.

## Roadmap

Ogni punto è un ramo e una pull request a parte. Dopo ogni punto si rifanno le misure e gli 8 test.

### 1. Pesare meno
- [ ] Spegnere la registrazione diagnostica, con una voce in Opzioni per riaccenderla quando serve segnalare un
  problema, e togliere le vecchie registrazioni. *Misura: MB scritti in 10 minuti, da circa 50 a zero.* Piccolo.
- [ ] Provare il codice ricompilato con `-O2` e `-Os` invece di `-O3`. Si tiene solo se il programma cala molto e il
  tempo per fotogramma, da soli e in 4, non peggiora più del 5%. *Misura: MB e ms.* Piccolo, ma richiede una
  compilazione completa per ogni prova.

### 2. Girare sui PC deboli
- [ ] Uno script di misura ripetibile (`tools/`): tempo medio e fotogrammi peggiori, memoria, disco; da soli, in
  widescreen e in 4. Piccolo.
- [ ] Trovare con un profilatore dove va il tempo e correggere i punti più pesanti, prima quelli dell'online. Medio.
- [ ] Provare Leggera su un PC debole e su un telefono veri, e correggere di conseguenza il livello Automatico.
  *Obiettivo: 60 fotogrammi al secondo in Bilanciata, o Leggera senza rallentamenti.* Serve il dispositivo.

### 3. Immagine HD e 4K
- [ ] Un ingrandimento nuovo, scritto da noi per la scheda grafica, che lavora alla risoluzione vera dello schermo
  (1080p, 1440p, 4K). Vale da soli e online, senza toccare la partita degli altri. Medio.
- [ ] Nuovo livello "Ultra (4K)" e scelta automatica secondo la scheda grafica. Senza una scheda adatta resta tutto
  com'è oggi. *Misura: sotto 1 ms di processore in più; 60 fotogrammi al secondo in 4K.*
- [ ] Lo stesso filtro su Android, dove oggi non ce n'è nessuno.

### 4. Pacchetti di texture HD
- [ ] Prova di fattibilità: riconoscere un personaggio in memoria e sostituirlo con un'immagine 4x di prova disegnata
  da noi. Se non regge (animazioni, cambi di colore, trasparenze) ci si ferma qui. Medio.
- [ ] Supporto completo: cartella `texture-packs`, scelta in Opzioni, memoria limitata, livelli HD (4x) e 4K, da soli e
  online. Grande: il disegno del gioco va rifatto ad alta risoluzione sulla scheda grafica.
- [ ] Strumento che esporta i disegni dalla ROM del giocatore sul suo PC, per chi vuole creare un pacchetto.

### 5. Grafica nostra (facoltativa)
- [ ] Cornici originali per le bande laterali e menu più definiti in 4K.

**Ordine consigliato: 1, 2, 3, poi la prova di fattibilità del 4.** I primi tre servono a tutti; il 4 è il più lungo e
serve solo a chi ha un pacchetto.

## Cosa significa "finito"

- Un PC debole e un telefono veri giocano da soli senza rallentamenti.
- In 4K l'immagine è calcolata alla risoluzione dello schermo, a 60 fotogrammi al secondo.
- KAMO installato occupa meno di oggi e non cresce giocando.
- Gli 8 test passano e la partita online resta identica per tutti.

## Regole dell'area

- Mai nel repository: disegni del gioco, texture ricavate, screenshot.
- Il filtro nuovo si scrive da zero; per usare codice di altri si chiede prima al maintainer.
- La grafica non cambia mai lo stato della console: online ognuno sceglie la sua.
- Ogni modifica in `external/` ha la sua patch; il numero si concorda con le altre chat.
