# Multiplayer

Kirby & The Amazing Mirror supports up to four players over the Game Boy Advance link cable, with
one cartridge per player. KAMO runs that mode unchanged and replaces the cable with the internet.
Online play is GBARecomp's whole-session netplay; this page explains it for KAMO.

## The link cable

The game uses the serial port in **multiplayer mode**. Player 1 is the parent; players 2–4 are
children. Many times per frame the parent starts a transfer: every console sends 16 bits and
receives the values of all four. The game checks that every console stays in step and shows
*Communication Error!* when one falls behind.

## Why the cable never goes over the network

Emulators that offer link play usually forward each serial transfer to the other players. Each
transfer must be answered almost immediately, many times per frame, so even a short delay over
the internet stalls the game or breaks its synchronisation.

KAMO uses **input-based netcode** instead:

```
        Player 1's PC                              Player 2's PC
┌──────────────────────────────┐          ┌──────────────────────────────┐
│ Console 1 ─┐                 │          │ Console 1 ─┐                 │
│ Console 2 ─┼─ virtual cable  │          │ Console 2 ─┼─ virtual cable  │
│ Shows console 1              │          │ Shows console 2              │
└──────────────┬───────────────┘          └──────────────┬───────────────┘
               │      button presses, once per frame     │
               └──────────────── internet ───────────────┘
```

- Every PC runs **all the consoles** of the match, joined by an in-process cable.
- Only **button presses** travel over the network: a few bytes per player per frame.
- The recompiled game and the runtime are deterministic, so identical input gives identical
  consoles on every PC. Each player sees and hears only their own console.
- The image filter (Options > Picture) only changes the picture each PC shows, after
  its console drew the frame, so players can pick different ones.
- Netplay refuses the interpreter fallback: every piece of game code a match reaches must have
  been recompiled. Code the recompiler missed is added to `recomp/game.toml`.

### Rollback and delay-sync

Two players use **rollback** by default: local input applies after the delay, remote input is
waited for a few milliseconds and then predicted, and when the prediction is wrong the consoles
are restored and re-run. From the command line three or four players use **delay-sync**: input
applies a few frames after it is pressed (`--netplay-delay`, default 6). Rooms from the menu
start in rollback at every size. Both modes work at every size.

**Input delay.** From the menu, the host's delay starts from the room's pings: it must cover the
slowest path an input takes, which with three or four players is guest → host → guest. The
lobby measures pings through its server, so the start errs high; recomp-net's delay controller
then lowers it within seconds and raises it when inputs arrive late. A delay fixed in
**Options > Online** turns that controller off for the match (`RBE_RB_AUTO_DELAY=0`).

### Starting and saving a match

The ROM never travels over the network. Each player uses their own; the match checks the ROM and
the KAMO build of every player before the first frame and refuses mismatches. No BIOS is used:
every console boots straight into the cartridge and its BIOS calls are serviced natively, the
same way on every PC.

Closing the game window asks every player to save together. The PCs agree on one frame and each
writes the same **paired archive** (`netplay/session-<ID>.paired`) holding every console. A new
match can be resumed from that archive with `--continue-online` / `--netplay-resume <file>`
(every player must resume the same match with the same KAMO version); the menu instead continues
through each player's single-player save, below.

**Your single-player save.** A new match starts each console from its player's own save
(`saves/kirby-amazing-mirror.sav` in KAMO's folder). The match is written back to it only when **Options > Online >
Copy my online progress to my single-player save** is on (the default; ini key
`online_to_single_save`):

- Once everyone has agreed the save, each PC writes only its own player's console save to that
  file. The bytes are decoded from the agreed state that the archive stores, never from frames
  the PCs have not all confirmed (`recomp/patches/gbarecomp-0007-agreed-owner-save.patch`).
- Only if the file still holds the save that console started the match with, or if there is no
  file and the match was a new one. The write is atomic; the old file is kept as
  `kirby-amazing-mirror.sav.before-online.bak`, one backup that each copy replaces.
- Otherwise the progress stays in the archive: the player played alone since, the match was saved
  before the option was on, or a resumed match seated the player at another player's console.
- Only matches started from the menu copy; command-line netplay never writes the `.sav`. Nothing
  is read back into a match, so this cannot desync, and players in one room may choose
  differently. The next menu and `netplay/online.log` say how it went.

## Rooms

KAMO's **Play online** screen, through recomp-ui's lobby backend, has two kinds of room; the
button at its bottom right switches between them:

- **Internet rooms** on the public lobby server `netplay.retcomm.net` (Discord sign-in).
- **LAN / Direct IP rooms** without a server or sign-in (below).

| | Public | Private | LAN / Direct IP |
|---|---|---|---|
| Listed in the room browser | ✅ | ❌ | On the local network |
| Password | — | ✅ | Optional |
| Players | 2–4 | 2–4 | 2–4 |

Inside a room, players can chat; the host is marked with a crown.
Rooms of another KAMO version are shown but cannot be joined. Direct IP play is also available
from the command line for up to four players (see [`recomp/README.md`](../recomp/README.md)).

### How an Internet room's match travels

The lobby server picks the route when the host starts:

- **The host carries the match over ICE** (0.6.0): while the room waits, every guest connects a
  direct link to the host with ICE (libjuice, STUN hole punching through both routers), and the
  match runs over those same links: the host relays every guest's input to the others. **No
  port is opened, mapped or forwarded on any PC** (no UPnP). KAMO builds recomp-net with
  `RNET_ENABLE_ICE=ON`, and `recomp/patches/gbarecomp-0012-ice-host-relay.patch` hands the
  connected links to GBARecomp's match (`rnet_lobby_ice_take_*`,
  `rnet_session_start_ice_hub_adopt` / `rnet_session_adopt_ice_agent`). The room's
  **Connection** line says how many players are connected; **Start match** waits until all are.
  There is no TURN server: a network that blocks direct links (some mobile or office networks,
  symmetric NAT on both sides) cannot connect; another player can host then.
- A build without ICE keeps the older route: the host's UDP port, opened with UPnP or forwarded
  (`recomp/patches/recomp-net-0001-host-relay-without-ice.patch`).
- **Input delay**: the match starts at no more than 7 frames (the lobby's ping runs through its
  server and overstates a direct link), and the delay controller may climb to 10 frames with
  three or four players (`recomp/patches/recomp-net-0003-delay-cap.patch`). It never lowers the
  delay under the link's round trip plus two frames, and a seat whose lead sits two frames under
  what the link allows is paced like one past the confirmed inputs: real matches had one player
  at margin 0 (stalling, 56-57 fps) and another at 12, whatever the delay. It also raises the
  delay when a 5 s window spent 5 % of its time waiting on rows, however small each wait: a
  3-seat LAN room held delay 3 at 48-51 fps on every PC, and 59.7 at delay 6
  (`recomp/patches/recomp-net-0005-delay-link-floor-skew-pacing.patch`).
- **A raise must buy pace.** The delay covers inputs that travel too long. It does nothing for
  a PC that cannot run the consoles at full speed: its inputs are late at every delay, and the
  whole room runs at its pace. Three windows with one at 25 ms a frame ran at 39 fps while the
  delay climbed 3 -> 5 -> 8. A raise made while the room runs under 58.5 frames a second is now
  judged ten seconds later: if the room gained less than 1 frame a second, the delay goes back
  and no raise is tried for 2 minutes (doubling up to 10 while it keeps failing)
  (`recomp/patches/recomp-net-0007-raise-must-buy-pace.patch`).
- **I'm ready** (0.6.3): online rooms work like LAN rooms. Everyone, the host too, starts not
  ready and presses **I'm ready**; the choice is announced again after a roster change
  (`rnet_lobby_set_manual_ready`, `recomp/patches/recomp-net-0006-manual-ready.patch`).
- **A player who stops answering**: the others see "Waiting for player N" over the game, and
  the match ends after 20 seconds instead of 60 (`recomp/patches/gbarecomp-0010-netplay-waits.patch`).
- **The online menu** (F1, Esc, a stick click) is the same menu as alone, with only what changes
  that PC (display, sound), the shortcuts and **Save and leave**. It does not pause the match;
  while it is open the game gets none of that player's buttons
  (`recomp/patches/gbarecomp-0011-online-menu.patch`).
- **Logs**: `netplay/online.log` records why a match failed, when it waited on a player, and
  every 30 s how many frames each seat's inputs trail the newest one (the PC that slows everyone
  down). `netplay/crash.log` records a KAMO that closed on an error.

The investigation behind this is in `.claude/issues/three-player-online/` (`ISSUE.md`,
`ANALYSIS.md`), with the three-window test `test3p.ps1`.

### LAN / Direct IP rooms

These use recomp-ui's 2–4 seat LAN room on recomp-net's LAN room module, which KAMO carries from
recomp-net 0.1.12 (`recomp/patches/recomp-net-0002-lan-room.patch`) and switches on with
`gbarecomp-0008-lan-room-seats.patch`.

- The host's UDP port (7777, or the next free one) carries the room and then the match; guests
  use 7778 or the next free one. Windows Firewall on the host must let KAMO in. Players outside
  the host's network also need that port forwarded to the host (no UPnP here).
- PCs on the same network list the room: the host announces it by UDP broadcast on port 48777,
  for private IPv4 addresses only. A PC only lists rooms if Windows Firewall lets KAMO receive
  on a private network. Anyone can also type the host's address (**Join by address**,
  port 7777 when none is given); the host's **Connection** line shows it and the PC's other
  addresses. A listed room is joined at the address its announce came from, not the one written
  in it, so a room heard over a virtual LAN (Radmin VPN, a second network card) is joined there
  (`recomp/patches/recomp-net-0004-lan-list-source-address.patch`).
- **I'm ready** is kept when players join or leave, and when the host's **Start match** sets the
  input delay: the room then asks every player to confirm the new settings before it starts.
- The match takes the command line's routes: a direct pair for two players, the host's hub for
  three or four. The delay and mode are set as in Internet rooms.
- `kamo.ini` keeps the last choice (`lan = 0|1`) and the last address joined (`lan_host`).

## Player colours and names

Each player picks a colour in **Options > Your Kirby**; in the match every PC draws that player's
Kirby in it and shows the players' names under their Kirbys.

- The game draws cable port N's Kirby with OBJ palette bank N and tiles `64*N .. 64*N+63`. Before
  each presented frame, KAMO reads the local console's palette RAM and OAM, redraws banks 0-3
  through the PPU's presentation-only palette override
  (`recomp/patches/gbarecomp-0005-obj-palette-override.patch`) and places the names from those
  sprites (`recomp/src/kamo_kirby.cpp`). Only banks that look like a Kirby palette are touched.
- Guest memory, save states and the netplay state never change, so colours can differ between
  PCs without a desync.
- In the room each player shares their colour as a chat line tagged `#kamo-color`, which KAMO
  hides; it is sent again whenever the player count changes, since a newcomer's chat starts
  empty. In LAN rooms, where a chat line is a single UDP datagram, it is also repeated 2 and 6
  seconds later. The room's player list shows each colour.
- Lobby seat `s` plays cable port `seat_machine[s]`. For testing several windows on one PC,
  `KAMO_KIRBY_COLOR=RRGGBB` gives one window its own colour.

## What a frame costs

Every PC runs all the consoles of the match on one processor core, and with rollback it also
saves and digests the whole session after every frame. Measured on a Ryzen 9 5900HS with one
window per player on the same PC (so each window had less than a whole PC):

| Players | Rollback | Delay-sync |
|---|---|---|
| 3 | 11.0 ms (15.5 in 0.6.4) | not measured again (10.8 in 0.6.4) |
| 4 | 15.4 ms (21.4 in 0.6.4) | 10.4 ms (15.5 in 0.6.4) |

A frame lasts 16.7 ms: in 0.6.4 four players in rollback could not hold 60 fps even there, and a
slower PC did not with three. The match then runs at the pace of that PC for everyone. Two
changes brought the cost down; every player needs the same KAMO version, as before:

- The session digest is a fast one, about 2 ms a frame less in rollback
  (`recomp/patches/gbarecomp-0015-fast-session-digest.patch`).
- Linked consoles run in longer spans (`recomp/patches/gbarecomp-0017-linked-console-spans.patch`).
  A console's code comes back to the scheduler at every function return, after 16-37 cycles on
  average, and each time the devices of every console were advanced: about 20,000 passes a
  frame with four consoles. A console now goes on up to the span it was given, and while every
  console is in multiplayer serial mode (the shortest transfer takes 5755 cycles) that span is
  up to 1023 cycles instead of 63: about 2,000 passes a frame. With either scheduling the test
  suite ends with the same work RAM and picture on every console (`link2`, `link4`,
  `subgames`).

What is left in rollback is saving the whole session after every frame (about 5 ms with four
consoles). Rooms from the menu start in rollback at every size; delay-sync for three or four is
lighter but has no delay controller, and is still to be tried between real PCs.

Two test switches for runs without players (never set by the menu): `GBA_NETPLAY_TEST_WORK_MS=<n>`
adds that much work to every frame of one window, a slow PC; `GBA_NETPLAY_TEST_MASH=<frames>`
changes that window's buttons every so many frames.

## Diagnosing a match

- **In the game**, **F** shows the FPS and, online, a line with a quality dot (green, yellow,
  red): the input lag, the current delay, the **margin** (how many frames early the other
  players' inputs arrive; at 0 or below the match waits or rolls back) and rollback frames per
  second (`recomp/patches/gbarecomp-0004-netplay-quality.patch`), then what a frame cost this
  PC in the last second (`this PC 13 ms`, marked `(slow)` from 15: a frame lasts 16.7 ms).
- **`netplay/online.log`** next to `KAMO.exe` records the room (players, connection status), the
  start (delay and why), the route each PC takes, a connection summary every 30 seconds
  (fps, margin, delay, rollback, freezes), how the match ended, and every lobby error code.
  Each summary ends with what a frame costs this PC: running every console (`sim`), showing the
  picture (`draw`) and re-running frames after a wrong prediction (`rollback work`)
  (`recomp/patches/gbarecomp-0016-netplay-frame-cost.patch`). The launch also names the graphics
  device (`graphics: ...`).
  Public addresses are shortened to their last number. Over 512 KB it moves to `online.old.log`.
- Lobby errors are shown with what to do and their code, for example `ice_not_connected` or
  `host_relay_unproven` when a guest cannot reach the host.
- For testing several windows on one PC, `KAMO_LOCAL_PEER=1` makes guests dial the host on
  `127.0.0.1` (a router may not loop a PC's own public address back to it).
- `KAMO_LAN_TEST=1` opens **Play online** on LAN / Direct IP rooms and gives each window its own
  name (`LAN-<n>`, never saved), to try a LAN room with several windows on one PC.
