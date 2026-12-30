# Area: online

Partite su internet e in LAN, da due a quattro giocatori.

## Obiettivo

Partite cooperative stabili fino a quattro giocatori tra dispositivi diversi, senza aprire porte sul router.

## Stato

- Ogni PC esegue tutte le console e in rete passano solo i tasti. Spiegazione in [MULTIPLAYER.md](../MULTIPLAYER.md).
- `net-delay`, `net-rollback` e `peers4` passano sulla 1.2.2, ma tutto su un solo PC (PR 13).
- 1.2.0: corrette le partite che si fermavano, per esempio restando nel menu "One player / Multiplayer" (PR 10).
- 1.2.1: durante l'online su Windows non si usa più DirectInput (PR 11).
- **Non verificato:** partita tra dispositivi separati con le versioni recenti, 3-4 giocatori tra PC veri, partita tra
  PC e Android, controller vero online, tutto il gioco online fino all'ultimo boss.

### Il fallimento di `peers4`

Durante la 1.2.0 una prova a quattro si è fermata: i giocatori 3 e 4 muti dal fotogramma 563. SDL ripete la ricerca
DirectInput quando un dispositivo viene collegato o tolto; se un altro non risponde, KAMO può restare fermo fino a un
minuto, e dopo 20 secondi gli altri lo danno per perso. Fermando apposta l'host per 55 secondi si ottiene lo stesso errore.
Con la correzione sono passati gli 8 test e altre 12 partite a quattro. **Non riprodotto:** il blocco a metà partita con
un vero dispositivo collegato o staccato.

## File coinvolti

- `recomp/src/kamo_frontend.*` (stanze), `kamo_kirby.*` (colori e nomi), `kamo_controllers.*`, `main.cpp`
- `external/gbarecomp` e la sua copia di recomp-net; `external/recomp-ui` (lobby)
- `recomp/patches/recomp-net-0001`-`0007`; `gbarecomp-0004`, `0005`, `0007`, `0008`, `0010`-`0012`, `0015`-`0017`
- `docs/MULTIPLAYER.md`; `.claude/issues/three-player-online/` (indagine e `test3p.ps1`)

## Prossimo passo

Proposto: una partita a due tra due PC veri con la 1.2.2, poi in tre o quattro. Conservare `netplay/online.log` di ogni
giocatore.

## Cosa significa "finito"

- Una partita di 3-4 giocatori tra PC separati arriva a un salvataggio comune e si riprende.
- Una partita con un controller vero, collegandolo o staccandolo, non si interrompe.
- PC e telefono giocano insieme.
- Gli 8 test passano e le voci online della [roadmap](../ROADMAP.md) sono spuntate.

## Decisioni già prese

- Tutti i giocatori devono avere la stessa versione di KAMO e la stessa ROM.
- In rete viaggiano solo i tasti; l'interprete resta vietato nelle partite online.
- L'host fa da ponte tramite ICE, senza porte da aprire. Non c'è un server TURN: alcune reti restano escluse.
- Prima di pubblicare una modifica di rete si provano tre giocatori in locale con `test3p.ps1`. Che sia stato fatto per le
  versioni 1.1.0-1.2.2: non verificato.
- Online su Windows niente DirectInput, salvo che il giocatore imposti `SDL_DIRECTINPUT_ENABLED`.
- Non lanciare due prove `peers4` insieme: usano le porte fisse 7845-7848.
