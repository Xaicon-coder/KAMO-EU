# Area: gioco

Codice ricompilato, copertura del gioco e widescreen.

## Obiettivo

Tutto Kirby & The Amazing Mirror (Europa) giocabile dall'inizio alla fine, da soli e con le console collegate, senza
codice mancante. Widescreen vero affidabile giocando da soli.

## Stato

- Il gioco europeo è ricompilato e si avvia senza BIOS. `boot`, `link2`, `link4`, `menus` e `subgames` passano (PR 13).
- Dalla 1.2.0 sono incluse 531 funzioni raggiunte solo tramite puntatori, che prima potevano fermare le partite
  online. Dopo la ricompilazione `tools/kamo_find_functions.py` non ne trova altre (PR 10).
- Il widescreen vero è in beta, solo giocando da soli, con quattro distanze. È stato controllato nella stanza centrale
  e nei livelli dimostrativi.
- **Non verificato:** partita completa, boss, effetti d'acqua, menu di pausa in widescreen, stanze molto affollate.

## File coinvolti

- `recomp/game.toml` (`[[extra_func]]`, `[[code_copy]]`, limiti degli sprite); `recomp/game.us.toml` è solo riferimento
- `recomp/src/kamo_game.*`, `kamo_widescreen.*`, `main.cpp`, `view_probe_adapter.cpp`
- `recomp/patches/gbarecomp-0002`, `0018`-`0021`
- `tools/kamo_find_functions.py`, `tools/kamo_test.ps1`, `tools/kamo_test.sh`, `tools/kamo_test_inputs/`
- `.claude/issues/true-widescreen/ISSUE.md`: da leggere prima di toccare il widescreen

## Prossimo passo

Proposto: una partita completa da soli su Windows con la 1.2.2. Annotare dove il gioco si ferma o si vede male e
guardare il file `recomp_master_misses_B8KP.toml.frag` accanto all'eseguibile, che elenca il codice mancante.

## Cosa significa "finito"

- Partita completa da soli, boss compresi, senza blocchi e senza codice mancante registrato.
- Widescreen controllato in quella partita e, per l'online, deciso se e come offrirlo.
- Gli 8 test passano e le due voci di copertura della [roadmap](../ROADMAP.md) sono spuntate.

## Decisioni già prese

- Nessun BIOS: le chiamate BIOS sono gestite in modo nativo.
- Online la vista resta originale o allargata: il widescreen vero vale solo da soli.
- La decompilazione pubblica del gioco si usa solo come riferimento da leggere, senza copiarne il codice.
- Il codice mancante si aggiunge a `game.toml` e si rigenera; non si modifica il codice generato.
