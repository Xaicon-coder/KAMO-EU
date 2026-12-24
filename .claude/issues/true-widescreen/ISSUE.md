# True 16:9 widescreen (issue #18 of the original OmegaElMegadivo/KAMO)

**Status:** first version, single player only, beta (`recomp/src/kamo_widescreen.cpp`).
Options > Picture > Picture (Original / Stretched / Widescreen near-farthest, one
choice) passes `--view-width` from `kWidescreenDistances` (284x160, 320x180, 356x200, 384x216;
saved as `widescreen_beta` + `widescreen_distance`, with `stretch` off). The in-game menu row
"Picture" (`display.view`, patch `gbarecomp-0021-picture-menu-row.patch` over the width plumbing
of `gbarecomp-0020-widescreen-menu-row.patch`) sets stretch and width live through the runtime's
`apply_runtime_view_geometry`; with no wide view allowed it offers only Original and Stretched. Alone, `configure_widescreen` is always installed (the view starts
at 240 without `--view-width`); `main.cpp` then installs
the Kirby view policy (never for netplay). `KAMO_WS_LOG=1` prints each status change.

## How it works

- The game's level state per player is `gCurLevelInfo[4]` at `0x02023530` (0x668 bytes each);
  the local player is the byte at `0x0203AD3C`. Offset `0xC0` holds three 0x40-byte background
  descriptors (one per room layer); `0x5F8` is the current room (`0xFFFF` = none).
- Descriptor fields used: `+0x0C` hardware map address, `+0x10` full tilemap, `+0x14/16` its
  size in tiles, `+0x1E/20` source origin, `+0x22/24` destination origin, `+0x2E` flags (bits
  0-1 hardware BG, `0x20` window mode, `0x40/0x80/0x100` unsupported), `+0x34/36` the scroll the
  hardware map was last copied for (set at VBlank, so it matches what is on screen).
- Window-mode layers (the room, BG3) copy the 31x21 tiles around the camera every VBlank; the
  margins read the same full tilemap at the neighbouring tiles. Only the room's own layer
  (descriptor 1) continues with real tiles; its background layers are stretched over the whole
  view instead (`stretched_background()` through `g_ws_bg_xy_provider`, per frame only for those
  BGs), because their maps are not drawn to continue: many are one screen tall, and repeating
  them left seams and a mosaic look.
- Every frame each layer is checked against the hardware map (three rows of on-screen tiles,
  95% must match). Only verified layers fill the margins; without a verified BG3 the margins are
  black. That also covers menus, the map, cutscenes and sub-games.
- The native picture is placed with `g_ws_native_view_left` and `g_ws_native_view_top` (patch
  `gbarecomp-0019-native-view-top.patch`) so the wide view stays inside the room: at a room's
  edge the picture slides over. Rooms narrower than the view get bars; a room shorter than the
  view keeps its top row at the top and repeats its bottom row below (the room layer holds its
  edge tiles past the map; backgrounds repeat or mirror). `view_geometry` sets the height from
  the width, so every distance is 16:9.
- The addresses come from the public katam decompilation (no licence; read as reference only,
  approved by the maintainer, no code copied).

## Checked (captures, 2026-12-06)

The hub room, the vertical shaft above it, the title demo levels (clouds, forest), the intro
cutscene (bars) and a 240-pixel room (bars). Sprites that cross the native edge draw into the
margins.

## Objects in the margins

The game spawns room objects about 32 pixels past each screen edge, but its sprite routines skip
any sprite outside x in [-width, 240]. `recomp/game.toml` lists those six THUMB compares as
`[[thumb_alu_immediate_override]]` (0x081561E0/E6 plain sprites, 0x0815666C/72 and
0x0815679E/A2 affine sprites; the Y limits y + height >= 0 and y <= 160 at 0x081561F0/F8,
0x0815667E/84 and 0x0815678E/92); while margins are on, `sprite_limits()` moves them to the
margins. OAM X is 9 bits and hardware reads 256-511 as negative, but the right margin reaches
past 255 from 284 wide on: `decode_sprite_x()` (`g_ws_obj_attr_x_provider`) reads a value as
left of the screen only when that lands in or near the left margin. Without it, objects on the
right only appeared once they were well inside the view. OAM Y is 8 bits, so `sprite_y()` (`g_ws_obj_attr_y_provider`) reads a Y in the rows
below the screen as below, not as wrapped above.
Without widescreen (and online) the callback is not installed and the original values are used.
Checked with an A/B capture of the title demo: items and objects appear in the margins.

## Not done yet

- HUD sprites (such as "DEMO") still slide with the native picture. The HUD itself is BG1 and
  is placed by `hud_provider()` (`g_ws_bg_xy_provider`): its top 32 rows stick to the view's
  top, its bottom 32 rows to the view's bottom; in those bands columns 0-149 stick to the left
  edge and 150-239 to the right edge; the rest is centred. Only while no room layer uses BG1.
- The other Kirbys' HUD sprites (katam `DrawHudOtherKirbys`): the HUD task pointer at
  `0x03000010`, its struct has the icon state at `+0x15` (1 offscreen marker, 2 other room) and
  `Sprite[3][4]` at `+0x20`. `find_hud_icons()` matches OAM entries by those sprites' tiles and
  position; other-room icons move with the HUD's left side, offscreen markers are clamped to the
  wide view's edges (the game's rule, with gKirbys `0x02020EE0` and the camera at LevelInfo
  `+0x0C`). Offscreen markers checked in a capture; other-room icons not seen yet.
- Object windows: the game spawns a room's objects 2 blocks (32 px) past the native screen
  (`CreateLevelObjects` 0x0800A08C, scroll spawns 0x0800A60C/0x0800A6E8 with the column/row
  helpers 0x0800A2B4/0x0800A460) and removes them 48 px past it (0x0803D6B4, 0x0803D80C,
  0x0803D8AC). `object_windows()` widens both by the view's widest margin in blocks on every side
  (the native picture slides at room edges, so either side can need all of it). The HUD's
  offscreen-Kirby test (0x0803D938) uses the wide view's centre and size. More objects can be
  alive at once; dense rooms are unchecked.
- No full playthrough yet: boss rooms, water/HDMA effects and the pause menu are unchecked.
- Online: `GbaNetplayViewPolicy` stays `supported = false` (`kamo_game.cpp`).
