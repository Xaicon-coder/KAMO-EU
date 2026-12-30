# Area: interfaccia

Menu di KAMO, livelli grafici, prova delle prestazioni, controller e lingue.

## Obiettivo

Menu usabili con tastiera e controller, in cinque lingue, e impostazioni grafiche adatte anche a un PC lento.

## Stato

- Livelli grafici Automatica, Leggera, Bilanciata, Alta, Massima e Personalizzata, con la prova delle prestazioni al primo
  avvio: pubblicati nella 1.1.0. Sul PC di prova, veloce, la prova dura circa 7 secondi e sceglie Massima (PR 6).
- "Leggera" vista a schermo a 29,9 fotogrammi al secondo; il gioco mantiene la sua velocità (PR 6).
- L'avvio non resta più bloccato quando un dispositivo USB non risponde (1.1.1, PR 9).
- Inglese, spagnolo, italiano, francese e tedesco: `kamo_check_texts.py` senza problemi, nei controlli GitHub.
- **Non verificato:** PC davvero lento; controller vero; filtri HQ dentro il gioco; scelta della scheda grafica su un
  portatile con due schede; stanze online, menu di gioco e installer visti in francese e tedesco; testi francesi e
  tedeschi riletti da madrelingua.

## File coinvolti

- Menu: `recomp/src/kamo_frontend.*`, `kamo_game_menu.*`, `kamo_settings.*`, `assets/menu/`
- Grafica: `recomp/src/kamo_graphics.*`, `kamo_performance.*`, `kamo_gpu.*`; `recomp/tests/graphics_test.cpp`,
  `performance_test.cpp`
- Controller: `recomp/src/kamo_controllers.*`, `main.cpp`
- Lingue: `recomp/src/kamo_language*.cpp`, `recomp/tests/language_test.cpp`, `tools/kamo_check_texts.py`
- Patch: `gbarecomp-0003`, `0006`, `0009`, `0013`, `0014`, `0022`-`0024`, `0026`, `0027`; `recomp-ui-0001`, `0002`

## Prossimo passo

Proposto: provare un controller vero con la 1.2.2, acceso prima e poi dopo l'avvio, nei menu e in partita.

## Cosa significa "finito"

- Un controller vero funziona nei menu e nel gioco, collegato prima o dopo l'avvio.
- "Leggera" provata su un PC lento, con un livello Automatico adatto.
- Francese e tedesco letti da madrelingua e visti in tutte le schermate.
- Le voci corrispondenti della [roadmap](../ROADMAP.md) sono spuntate.

## Decisioni già prese

- La prova delle prestazioni parte una sola volta su una copia nuova, si può saltare e ripetere. Chi ha già KAMO mantiene
  le sue impostazioni come "Personalizzata".
- "Leggera" disegna un fotogramma su due e vale solo giocando da soli.
- Widescreen, colori e linee di scansione non fanno parte del livello grafico.
- Se la ricerca DirectInput non finisce entro un secondo viene esclusa per quell'avvio; i controller si cercano in altri modi.
- Francese e tedesco sono pubblicati anche senza rilettura; le correzioni si raccolgono nelle issue.
