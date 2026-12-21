#include "kamo_widescreen.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>

#include "gba_bus.h"
#include "gba_ppu.h"
#include "runtime.h"
#include "runtime_arm.h"
#include "runtime_bus_bridge.h"
#include "view_config.h"

// How the game draws a room (facts about the game's memory, see .claude/issues/true-widescreen):
// each player's level state holds three background descriptors, one per room layer. A layer
// whose map is larger than the screen is drawn in "window" mode: at every VBlank the game copies
// the 31x21 tiles around the camera from the layer's full tilemap into a fixed spot of the
// hardware map, keeps only the fine scroll (0-7) in the scroll register, and records the scroll
// it copied for. That record lets us read any tile left or right of the 240-pixel screen from the
// same full tilemap, so the margins show what the game would have drawn there.
// The addresses and layouts below were looked up in the public katam decompilation project
// (reference only, no code taken) and are checked against the screen every frame.

namespace kamo {
namespace {

// Level state of each player (0x668 bytes) and the local player's index, in EWRAM.
constexpr std::uint32_t kLevelInfo = 0x02023530;
constexpr std::uint32_t kLevelInfoSize = 0x668;
constexpr std::uint32_t kLocalPlayerId = 0x0203AD3C;
// Inside a level state.
constexpr std::uint32_t kRoomBackgrounds = 0xC0;  // three background descriptors, 0x40 bytes each
constexpr std::uint32_t kBackgroundSize = 0x40;
constexpr std::uint32_t kCurrentRoom = 0x5F8;     // 0xFFFF: no room
// Inside a background descriptor.
constexpr std::uint32_t kBgTilemapVram = 0x0C;    // hardware map the layer is copied to
constexpr std::uint32_t kBgSource = 0x10;         // the layer's full tilemap
constexpr std::uint32_t kBgWidth = 0x14;          // full tilemap size, in tiles
constexpr std::uint32_t kBgHeight = 0x16;
constexpr std::uint32_t kBgSourceX = 0x1E;        // first tile copied, in the full tilemap
constexpr std::uint32_t kBgSourceY = 0x20;
constexpr std::uint32_t kBgDestX = 0x22;          // where it goes, in the hardware map
constexpr std::uint32_t kBgDestY = 0x24;
constexpr std::uint32_t kBgFlags = 0x2E;          // bits 0-1: hardware BG; 0x20: window mode
constexpr std::uint32_t kBgCopiedScrollX = 0x34;  // the scroll the hardware map was copied for
constexpr std::uint32_t kBgCopiedScrollY = 0x36;

constexpr unsigned kFlagWindow = 0x20;
constexpr unsigned kFlagUnsupported = 0x40 | 0x80 | 0x100;  // block maps and flipped copies

// A margin layer is used only when this share of its on-screen tiles matches the hardware map.
constexpr int kMinMatchPercent = 95;

// The gameplay HUD's sprites for the other Kirbys (katam: GameplayHud, DrawHudOtherKirbys).
constexpr std::uint32_t kKirbys = 0x02020EE0;          // gKirbys[4]
constexpr std::uint32_t kKirbySize = 0x1A8;
constexpr std::uint32_t kKirbyX = 0x40, kKirbyY = 0x44;  // 24.8 fixed point, room pixels
constexpr std::uint32_t kKirbyCount = 0x0203AD44;      // gNumKirbys
constexpr std::uint32_t kHudTaskPtr = 0x03000010;      // gGameplayHudTask
constexpr std::uint32_t kTaskStructOffset = 0x06, kTaskFlags = 0x12;
constexpr unsigned kTaskUseEwram = 0x10;
constexpr std::uint32_t kHudIconState = 0x15;  // per Kirby: 1 offscreen in this room, 2 other room
constexpr std::uint32_t kHudSprites = 0x20;    // Sprite[3][4]: body, ability, effect per Kirby
constexpr std::uint32_t kSpriteSize = 0x28;
constexpr std::uint32_t kSpriteTiles = 0x00, kSpriteX = 0x10, kSpriteY = 0x12;
constexpr std::uint32_t kViewport = 0x0C;      // LevelInfo: camera, 24.8 fixed point

struct Layer {
    bool ready = false;
    const std::uint8_t* map = nullptr;  // full tilemap, host memory
    int width = 0, height = 0;          // in tiles
    int origin_x = 0, origin_y = 0;     // full-tilemap tile under hardware tile (0, 0) of the screen
    int hofs = 0, vofs = 0;             // scroll registers this frame
    // How the margins continue past the map's edges: repeat it (backgrounds drawn to loop), mirror
    // it (a one-screen picture, which would leave a seam), or hold its edge tiles (the room itself:
    // the game never shows past it, and the edge row is usually solid ground or sky).
    enum class Edge { Repeat, Mirror, Hold } edge = Edge::Repeat;
    bool window = false;  // copied around the camera (room layers); otherwise a whole background
};

struct State {
    std::array<Layer, 4> layers;
    bool room = false;  // the room's main layer verified: margins on
    std::uint32_t extra_left = 0;
    int last_status = -1;
    bool log = false;
    // Sprite limits the game uses while margins are on, and the rows above/below the screen.
    int sprite_left = 0, sprite_right = 240, sprite_top = 0, sprite_bottom = 160;
    int extra_top = 0, extra_bottom = 0;
    // The view's widest margins, in 16-pixel blocks: the game's object spawn and despawn windows
    // grow by this much on every side (0 without widescreen).
    int spawn_x = 0, spawn_y = 0;
    // The view's centre and half size in native coordinates, for the HUD's offscreen-Kirby test.
    int centre_x = 120, centre_y = 80, half_w = 120, half_h = 80;
    // The HUD layer (BG1 when no room layer uses it), placed on the screen instead of the native
    // picture: native-relative positions of its 240x160 box, by band.
    bool hud = false;
    int hud_left = 0, hud_top_band = 0, hud_middle_band = 0, hud_bottom_band = 0;
    int hud_left_edge = 0, hud_right_edge = 0;  // the box at the view's left / right edge
    // The room's background layers: stretched over the view instead of repeated (their maps are
    // not drawn to continue past what the native screen shows).
    unsigned stretched = 0;  // bit per BG
    int view_left = 0, view_top = 0, view_w = 240, view_h = 160;
    // The other Kirbys' HUD icons this frame: their tiles, where the game put them, and the move
    // that puts them on the wide view instead.
    struct Icon { int tile_lo = 0, tile_hi = 0, x = 0, y = 0, dx = 0, dy = 0; };
    std::array<Icon, 9> icons;
    int icon_count = 0;
} g;

// The HUD's bands in native rows: the phone and battery at the top, the ability name, lives,
// health and area name at the bottom. Each band sticks to its own edge of the screen.
constexpr int kHudBg = 1;
constexpr int kHudTopRows = 32, kHudBottomRows = 32;
// In those bands, columns left of this stick to the view's left edge (phone, ability, lives,
// health), the rest to its right edge (area name, boss health).
constexpr int kHudSplitColumn = 150;

int floor_div(int value, int d) { return value >= 0 ? value / d : -((-value + d - 1) / d); }
int wrap(int value, int m) { return (value % m + m) % m; }
unsigned u16_at(const std::uint8_t* p) { return p[0] | (unsigned(p[1]) << 8); }
std::uint32_t u32_at(const std::uint8_t* p) { return u16_at(p) | (std::uint32_t(u16_at(p + 2)) << 16); }

// Host pointer to `bytes` bytes of guest memory at `addr`, or null.
const std::uint8_t* guest(gba::GbaBus& bus, std::uint32_t addr, std::uint32_t bytes) {
    auto inside = [&](std::uint32_t base, std::size_t size) {
        return addr >= base && addr - base <= size && bytes <= size - (addr - base);
    };
    if (inside(0x02000000, 0x40000)) return bus.ewram_ptr() + (addr - 0x02000000);
    if (inside(0x03000000, 0x8000)) return bus.iwram_ptr() + (addr - 0x03000000);
    if (bus.rom_ptr() && inside(0x08000000, bus.rom_size())) return bus.rom_ptr() + (addr - 0x08000000);
    const auto vram = bus.vram_read_view();
    if (inside(0x06000000, vram.size())) return vram.data() + (addr - 0x06000000);
    return nullptr;
}

std::uint16_t source_entry(const Layer& l, int tile_x, int tile_y) {
    const int x = wrap(l.origin_x + tile_x, l.width), y = wrap(l.origin_y + tile_y, l.height);
    return static_cast<std::uint16_t>(u16_at(l.map + (std::size_t(y) * l.width + x) * 2));
}

// Map coordinate `v` on an axis of `size` tiles, per the layer's edge rule. Sets `flipped` when the
// tile shows mirrored.
int edge_coordinate(Layer::Edge edge, int v, int size, bool& flipped) {
    flipped = false;
    if (v >= 0 && v < size) return v;
    switch (edge) {
    case Layer::Edge::Hold: return std::clamp(v, 0, size - 1);
    case Layer::Edge::Mirror: {
        const int m = wrap(v, 2 * size);
        flipped = m >= size;
        return flipped ? 2 * size - 1 - m : m;
    }
    default: return wrap(v, size);
    }
}

// The entry a margin shows: the tile at the neighbouring map position, past the map's edges as the
// layer's edge rule says.
std::uint16_t margin_entry(const Layer& l, int tile_x, int tile_y) {
    bool flip_x, flip_y;
    const int x = edge_coordinate(l.edge, l.origin_x + tile_x, l.width, flip_x);
    const int y = edge_coordinate(l.edge, l.origin_y + tile_y, l.height, flip_y);
    const unsigned entry = u16_at(l.map + (std::size_t(y) * l.width + x) * 2);
    return static_cast<std::uint16_t>(entry ^ (flip_x ? 0x400 : 0) ^ (flip_y ? 0x800 : 0));
}

// The hardware map entry of text BG `bg` at hardware tile (x, y).
std::uint16_t hardware_entry(const std::uint8_t* io, const std::uint8_t* vram, int bg, int x, int y) {
    const unsigned cnt = u16_at(io + 0x08 + bg * 2);
    const unsigned size = cnt >> 14;
    const int wide = (size & 1) ? 64 : 32, tall = (size & 2) ? 64 : 32;
    x = wrap(x, wide);
    y = wrap(y, tall);
    const unsigned block = (x >> 5) + (y >> 5) * (wide / 32);
    const unsigned off = ((cnt >> 8) & 31) * 0x800 + block * 0x800 + ((y & 31) * 32 + (x & 31)) * 2;
    return off + 1 < 0x10000 ? static_cast<std::uint16_t>(u16_at(vram + off)) : 0;
}

// Reads one room layer and checks it against what is on screen. Leaves `out` not ready when the
// descriptor is not a window-mode copy into this hardware BG, or when the screen disagrees.
void prepare_layer(gba::GbaBus& bus, const std::uint8_t* io, const std::uint8_t* d, int bg, Layer& out) {
    out = Layer{};
    const unsigned flags = u16_at(d + kBgFlags);
    if ((flags & 3) != unsigned(bg) || (flags & kFlagUnsupported)) return;
    const unsigned cnt = u16_at(io + 0x08 + bg * 2);
    if (cnt & 0x80) return;  // 256-colour maps are not used by rooms
    if (u32_at(d + kBgTilemapVram) != 0x06000000u + ((cnt >> 8) & 31) * 0x800) return;
    const int width = u16_at(d + kBgWidth), height = u16_at(d + kBgHeight);
    if (width < 1 || height < 1 || width > 1024 || height > 1024) return;
    const auto* map = guest(bus, u32_at(d + kBgSource), std::uint32_t(width) * height * 2);
    if (!map) return;
    out.map = map;
    out.width = width;
    out.height = height;
    // A window-mode layer moves its copy with the camera; any other layer is copied whole once and
    // scrolled by the hardware, so its scroll is all in the register and repeats every map width.
    out.origin_x = int(u16_at(d + kBgSourceX)) - int(u16_at(d + kBgDestX));
    out.origin_y = int(u16_at(d + kBgSourceY)) - int(u16_at(d + kBgDestY));
    out.window = (flags & kFlagWindow) != 0;
    if (flags & kFlagWindow) {
        out.origin_x += int(u16_at(d + kBgCopiedScrollX)) / 8;
        out.origin_y += int(u16_at(d + kBgCopiedScrollY)) / 8;
    } else if (width * 8 <= int(gba::GbaPpu::kScreenWidth)) {
        out.edge = Layer::Edge::Mirror;
    }
    out.hofs = u16_at(io + 0x10 + bg * 4) & 0x1FF;
    out.vofs = u16_at(io + 0x12 + bg * 4) & 0x1FF;

    // Every on-screen tile of three rows must come from the same place we will read the margins
    // from. This also rejects scenes that reuse the layer for something else (menus, the map).
    const auto* vram = bus.vram_read_view().data();
    int compared = 0, matched = 0;
    for (int row : {0, 9, 19}) {
        const int ty = floor_div(row * 8 + out.vofs, 8);
        for (int tx = floor_div(out.hofs, 8), end = floor_div(239 + out.hofs, 8); tx <= end; ++tx) {
            ++compared;
            matched += source_entry(out, tx, ty) == hardware_entry(io, vram, bg, tx, ty);
        }
    }
    out.ready = compared > 0 && matched * 100 >= compared * kMinMatchPercent;
}

// The game's sprite routines skip a sprite unless x + width >= 0, x <= 240, y + height >= 0 and
// y <= 160 (game.toml lists the exact compares). Objects already exist a little past the screen,
// so with margins on the limits move out to the margins and those objects are drawn there
// instead of popping in.
// The game spawns a room's objects in a window 2 blocks (32 pixels) past the native screen and
// removes them 48 pixels past it (game.toml lists the compares). With a wider view both windows
// grow by the view's widest margin on every side, so objects appear outside the view instead of
// in it. Every side gets the widest margin because the native picture slides at room edges.
int object_windows(std::uint32_t pc, std::uint32_t original, std::uint32_t* out) {
    if (!g.spawn_x && !g.spawn_y) return 0;
    int value;
    std::uint32_t expected;
    switch (pc) {
    case 0x0800A0F2: case 0x0800A718: value = 2 + g.spawn_x; expected = 2; break;
    case 0x0800A100: case 0x0800A722: value = 2 + g.spawn_y; expected = 2; break;
    case 0x0800A1EC: value = 21 + 2 * g.spawn_x; expected = 21; break;
    case 0x0800A20E: value = 16 + 2 * g.spawn_y; expected = 16; break;
    case 0x0800A68C: case 0x0800A4F8: value = 19 + 2 * g.spawn_x; expected = 19; break;
    case 0x0800A6D4: case 0x0800A34C: value = 14 + 2 * g.spawn_y; expected = 14; break;; break;
    case 0x0803D7C4: case 0x0803D802: case 0x0803D8B4: case 0x0803D942:
        value = 168 + 16 * g.spawn_x; expected = 168; break;
    case 0x0803D7D8: case 0x0803D81A: case 0x0803D8C8: case 0x0803D956:
        value = 128 + 16 * g.spawn_y; expected = 128; break;
    default: return -1;  // not an object window instruction
    }
    if (original != expected) return 0;
    *out = static_cast<std::uint32_t>(value);
    return 1;
}

int sprite_limits(std::uint32_t pc, std::uint32_t original, std::uint32_t* out) {
    if (const int windows = object_windows(pc, original, out); windows >= 0) return windows;
    if (!g.room) return 0;
    // The HUD's offscreen-Kirby test, against the wide view: no marker for a Kirby in the margins.
    switch (pc) {
    case 0x0803D9A6: if (original != 120) return 0; *out = std::uint32_t(g.centre_x); return 1;
    case 0x0803D9B4: if (original != 135) return 0; *out = std::uint32_t(g.half_w + 15); return 1;
    case 0x0803D9BE: if (original != 80) return 0; *out = std::uint32_t(g.centre_y); return 1;
    case 0x0803D9CC: if (original != 95) return 0; *out = std::uint32_t(g.half_h + 15); return 1;
    }
    int limit;
    std::uint32_t expected;
    switch (pc) {
    case 0x08156B1C: case 0x08156FA8: case 0x081570DA: limit = g.sprite_left; expected = 0; break;
    case 0x08156B22: case 0x08156FAE: case 0x081570DE: limit = g.sprite_right; expected = 240; break;
    case 0x08156B2C: case 0x08156FBA: case 0x081570CA: limit = g.sprite_top; expected = 0; break;
    case 0x08156B34: case 0x08156FC0: case 0x081570CE: limit = g.sprite_bottom; expected = 160; break;
    default: return 0;
    }
    if (original != expected) return 0;  // not the instruction game.toml describes: keep it
    *out = static_cast<std::uint32_t>(limit);
    return 1;
}

// The HUD icon this sprite belongs to, or null: its tiles and a position near the icon's.
const State::Icon* hud_icon(std::uint16_t attr0, std::uint16_t attr1, std::uint16_t attr2) {
    if (!g.icon_count) return nullptr;
    const int tile = attr2 & 1023;
    int x = attr1 & 511, y = attr0 & 255;
    if (x >= 256) x -= 512;
    if (y >= 160) y -= 256;
    for (int i = 0; i < g.icon_count; ++i) {
        const auto& icon = g.icons[i];
        if (tile >= icon.tile_lo && tile < icon.tile_hi && std::abs(x - icon.x) <= 40 && std::abs(y - icon.y) <= 40)
            return &icon;
    }
    return nullptr;
}

// Sprite Y is 8 bits, so a sprite just under the screen and one just above it share values. With
// rows below the screen, a Y that lands there means below; the rest wraps above, as on hardware.
int sprite_y(int, std::uint16_t attr0, std::uint16_t attr1, std::uint16_t attr2, int* out_y) {
    if (!g.room) return 0;
    const int raw = attr0 & 0xFF;
    int y = raw < 160 + g.extra_bottom ? raw : raw - 256;
    if (const auto* icon = hud_icon(attr0, attr1, attr2)) {
        y = (raw >= 160 ? raw - 256 : raw) + icon->dy;
    } else if (!g.extra_top && !g.extra_bottom) {
        return 0;
    }
    *out_y = y;
    return 1;
}

// Sprite X is 9 bits, which hardware reads as -256..255. The view's right margin reaches past 255,
// so a value from 256 up means right of the screen unless it lands in (or just left of) the left
// margin. The two never overlap at any distance (a sprite is at most 64 pixels wide, 128 when
// affine double-size).
int decode_sprite_x(int raw) {
    if (raw < 256) return raw;
    const int left = raw - 512;
    return left + 128 >= g.sprite_left ? left : raw;
}

int sprite_x(int, std::uint16_t attr0, std::uint16_t attr1, std::uint16_t attr2, int* out_x) {
    if (!g.room) return 0;
    const auto* icon = hud_icon(attr0, attr1, attr2);
    const int raw = attr1 & 511;
    *out_x = icon ? (raw >= 256 ? raw - 512 : raw) + icon->dx : decode_sprite_x(raw);
    return 1;
}

// Finds the other Kirbys' HUD icons and where they go on the wide view. An icon in the HUD row
// (Kirby in another room) moves with the HUD's left side. An offscreen marker (Kirby in this room)
// is placed by the game's own rule, clamped to the wide view's edges instead of the native ones.
void find_hud_icons(gba::GbaBus& bus, const std::uint8_t* level, int view_left, int view_top, int view_w,
                    int view_h) {
    g.icon_count = 0;
    const std::uint8_t* iwram = bus.iwram_ptr();
    const std::uint8_t* ewram = bus.ewram_ptr();
    const std::uint32_t task_addr = u32_at(iwram + (kHudTaskPtr - 0x03000000));
    const auto* task = guest(bus, task_addr, 0x14);
    if (!task) return;
    const unsigned offset = u16_at(task + kTaskStructOffset);
    const std::uint32_t hud_addr = (u16_at(task + kTaskFlags) & kTaskUseEwram) ? 0x02000000u + offset * 4
                                                                              : 0x03000000u + offset;
    const auto* hud = guest(bus, hud_addr, kHudSprites + 12 * kSpriteSize);
    if (!hud) return;
    const unsigned count = std::min(4u, unsigned(ewram[kKirbyCount - 0x02000000]));
    const unsigned local = ewram[kLocalPlayerId - 0x02000000] & 3;
    const int left = -view_left, top = -view_top, right = view_w - view_left, bottom = view_h - view_top;
    for (unsigned i = 0; i < count; ++i) {
        const unsigned state = hud[kHudIconState + i];
        if (i == local || (state != 1 && state != 2)) continue;
        const std::uint8_t* body = hud + kHudSprites + i * kSpriteSize;
        const int bx = static_cast<std::int16_t>(u16_at(body + kSpriteX));
        const int by = static_cast<std::int16_t>(u16_at(body + kSpriteY));
        int dx, dy;
        if (state == 2) {
            dx = g.hud_left_edge;
            dy = by < 80 ? g.hud_top_band : g.hud_bottom_band;
        } else {
            const std::uint8_t* kirby = ewram + (kKirbys - 0x02000000) + i * kKirbySize;
            const int kx = (static_cast<std::int32_t>(u32_at(kirby + kKirbyX)) -
                            static_cast<std::int32_t>(u32_at(level + kViewport))) >> 8;
            const int ky = (static_cast<std::int32_t>(u32_at(kirby + kKirbyY)) -
                            static_cast<std::int32_t>(u32_at(level + kViewport + 4))) >> 8;
            dx = std::clamp(kx, left + 6, right - 8) - std::clamp(kx, 6, 232);
            dy = std::clamp(ky, top + 10, bottom - 20) - std::clamp(ky, 10, 140);
        }
        for (int part = 0; part < 3 && g.icon_count < int(g.icons.size()); ++part) {
            const std::uint8_t* sprite = hud + kHudSprites + (part * 4 + i) * kSpriteSize;
            const std::uint32_t tiles = u32_at(sprite + kSpriteTiles);
            if (tiles < 0x06010000u || tiles >= 0x06018000u) continue;
            const int tile = static_cast<int>((tiles - 0x06010000u) / 32);
            g.icons[g.icon_count++] = {tile, tile + 16, bx, by, dx, dy};
        }
    }
}

// A background layer would repeat or mirror in the margins, with seams where its map was never
// meant to continue (many are exactly one screen tall); instead the layer's native picture is
// stretched over the whole view (it keeps its own scrolling and parallax).
int stretched_background(int x, int y, int* source_x, int* source_y) {
    *source_x = std::clamp((x + g.view_left) * 240 / g.view_w, 0, 239);
    *source_y = std::clamp((y + g.view_top) * 160 / g.view_h, 0, 159);
    return 1;
}

// Moves the HUD layer's samples so the HUD stays put on the screen while the native picture
// slides at room edges, with each band at its own edge of the wider view.
int hud_provider(int bg, int x, int y, int* source_x, int* source_y) {
    if (g.room && bg >= 0 && bg < 4 && (g.stretched >> bg) & 1) return stretched_background(x, y, source_x, source_y);
    if (!g.hud || bg != kHudBg) return 0;
    int sx = x - g.hud_left;
    int sy = y - g.hud_bottom_band;
    bool edge_band = true;
    if (sy < 160 - kHudBottomRows) {
        sy = y - g.hud_top_band;
        if (sy >= kHudTopRows) {
            sy = y - g.hud_middle_band;
            if (sy < kHudTopRows || sy >= 160 - kHudBottomRows) return -1;
            edge_band = false;
        }
    }
    if (edge_band) {
        sx = x - g.hud_left_edge;
        if (sx < 0 || sx >= kHudSplitColumn) {
            sx = x - g.hud_right_edge;
            if (sx < kHudSplitColumn) return -1;
        }
    }
    if (sx < 0 || sx >= 240 || sy < 0 || sy >= 160) return -1;
    *source_x = sx;
    *source_y = sy;
    return 1;
}

int tile_provider(int bg, int hw_x, int screen_y, std::uint16_t* entry) {
    if (!g.room || bg < 0 || bg > 3 || !g.layers[bg].ready) return gba::kWsTilemapUnavailable;
    const Layer& l = g.layers[bg];
    *entry = margin_entry(l, floor_div(hw_x + l.hofs, 8), floor_div(screen_y + l.vofs, 8));
    return gba::kWsTilemapReplace;
}

void install(std::uint32_t extra_left, std::uint32_t) {
    g.extra_left = extra_left;
    g.log = std::getenv("KAMO_WS_LOG") != nullptr;
    gba::g_ws_tilemap_provider = tile_provider;
    gba::g_ws_bg_xy_provider = hud_provider;
    gba::g_ws_bg_xy_provider_layers = 1u << kHudBg;  // plus stretched backgrounds, per frame
    g_runtime_thumb_alu_imm_override = sprite_limits;
    gba::g_ws_obj_attr_y_provider = sprite_y;
    gba::g_ws_obj_attr_x_provider = sprite_x;
    gba::publish_read_only_wide_bg_providers(nullptr, true);
    gba::g_ws_authored_margin_layers = 1;
    gba::g_ws_pillarbox = 1;  // until the first room is verified
    gba::g_ws_native_view_left = static_cast<int>(extra_left);
}

void frame(const gbarecomp::ExtendedViewFrameInfo* info) {
    auto* bus = gbarecomp::active_bus();
    g.room = false;
    for (auto& l : g.layers) l = Layer{};
    int status = 0;  // 0 no room, 1 room too narrow, 2 margins on
    bool hud_free = true;  // no room layer uses the HUD's BG
    int room_layer = -1;   // the room's own BG
    int view_left = static_cast<int>(g.extra_left);
    int view_top = info ? static_cast<int>(info->extra_top) : 0;
    if (bus && info && info->io && info->view_width > gba::GbaPpu::kScreenWidth) {
        const std::uint8_t* ewram = bus->ewram_ptr();
        const unsigned player = ewram[kLocalPlayerId - 0x02000000] & 3;
        const std::uint8_t* level = ewram + (kLevelInfo - 0x02000000) + player * kLevelInfoSize;
        const unsigned dispcnt = u16_at(info->io);
        // The second descriptor is the room itself (the others are its backgrounds); without it
        // verified there is nothing authentic to widen.
        const int room_bg = u16_at(level + kRoomBackgrounds + kBackgroundSize + kBgFlags) & 3;
        room_layer = room_bg;
        if (u16_at(level + kCurrentRoom) != 0xFFFF && (dispcnt & 7) == 0 && !(dispcnt & 0x80)) {
            for (int i = 0; i < 3; ++i) {
                const std::uint8_t* d = level + kRoomBackgrounds + i * kBackgroundSize;
                const int bg = u16_at(d + kBgFlags) & 3;
                if (bg == kHudBg) hud_free = false;
                if (dispcnt & (0x100u << bg)) prepare_layer(*bus, info->io, d, bg, g.layers[bg]);
            }
        }
        Layer& main = g.layers[room_bg];
        main.edge = Layer::Edge::Hold;
        if (main.ready) {
            const int view = static_cast<int>(info->view_width);
            const int room_width = main.width * 8;
            if (room_width >= view) {
                // Where the screen's left edge is in the room, then keep the wide view inside it:
                // at the room's edges the native picture slides over instead of showing past them.
                const int camera = main.origin_x * 8 + main.hofs;
                const int lo = std::max(0, camera + view - room_width);
                const int hi = std::min(camera, view - static_cast<int>(gba::GbaPpu::kScreenWidth));
                if (lo <= hi) {
                    view_left = std::clamp(view_left, lo, hi);
                    g.room = true;
                    status = 2;
                }
                // The same vertically. A room shorter than the view keeps its top row at the
                // view's top; what is left below repeats the room's bottom row.
                const int view_h = static_cast<int>(info->view_height);
                const int camera_y = main.origin_y * 8 + main.vofs;
                const int top_lo = std::max(0, camera_y + view_h - main.height * 8);
                const int top_hi = std::min(camera_y, view_h - static_cast<int>(gba::GbaPpu::kScreenHeight));
                view_top = top_lo <= top_hi ? std::clamp(view_top, top_lo, top_hi) : std::max(0, top_hi);
            } else {
                status = 1;
            }
        }
    }
    gba::g_ws_native_view_left = view_left;
    gba::g_ws_native_view_top = view_top;
    const bool wide = info && info->view_width > gba::GbaPpu::kScreenWidth;
    g.spawn_x = wide ? (static_cast<int>(info->view_width) - 240 + 15) / 16 : 0;
    g.spawn_y = wide ? (static_cast<int>(info->view_height) - 160 + 15) / 16 : 0;
    g.hud = g.room && hud_free;
    if (g.room) {
        const int view_w = static_cast<int>(info->view_width), view_h = static_cast<int>(info->view_height);
        g.hud_left = (view_w - 240) / 2 - view_left;
        g.hud_top_band = -view_top;
        g.hud_middle_band = (view_h - 160) / 2 - view_top;
        g.hud_bottom_band = view_h - 160 - view_top;
        g.view_left = view_left;
        g.view_top = view_top;
        g.view_w = view_w;
        g.view_h = view_h;
        g.stretched = 0;
        for (int bg = 0; bg < 4; ++bg) {
            const Layer& l = g.layers[bg];
            if (l.ready && bg != room_layer) g.stretched |= 1u << bg;
        }
        g.half_w = view_w / 2;
        g.half_h = view_h / 2;
        g.centre_x = g.half_w - view_left;
        g.centre_y = g.half_h - view_top;
        g.hud_left_edge = -view_left;
        g.hud_right_edge = view_w - 240 - view_left;
        g.extra_top = view_top;
        g.extra_bottom = static_cast<int>(info->view_height) - static_cast<int>(gba::GbaPpu::kScreenHeight) - view_top;
        g.sprite_left = -view_left;
        g.sprite_right = static_cast<int>(info->view_width) - view_left;
        g.sprite_top = -g.extra_top;
        g.sprite_bottom = 160 + g.extra_bottom;
    }
    g.icon_count = 0;
    if (g.hud) {
        const std::uint8_t* ewram = bus->ewram_ptr();
        const unsigned player = ewram[kLocalPlayerId - 0x02000000] & 3;
        find_hud_icons(*bus, ewram + (kLevelInfo - 0x02000000) + player * kLevelInfoSize, view_left, view_top,
                       static_cast<int>(info->view_width), static_cast<int>(info->view_height));
    }
    if (!g.room) g.stretched = 0;
    gba::g_ws_bg_xy_provider_layers = (1u << kHudBg) | g.stretched;
    gba::g_ws_pillarbox = g.room ? 0 : 1;
    if (g.log && status != g.last_status) {
        std::fprintf(stderr, "[kamo:widescreen] frame=%llu %s bg0=%d bg2=%d bg3=%d\n",
                     info ? static_cast<unsigned long long>(info->frame_count) : 0ull,
                     status == 2 ? "room: margins on" : status == 1 ? "room narrower than the view: bars"
                                                                    : "no verified room: bars",
                     g.layers[0].ready, g.layers[2].ready, g.layers[3].ready);
    }
    g.last_status = status;
}

// The view's height follows its width, so every distance is 16:9.
void view_geometry(gbarecomp::ViewGeometry* geometry, int, int) {
    if (!geometry || geometry->width <= gba::GbaPpu::kScreenWidth) return;
    std::uint32_t height = 160;
    for (const auto& d : kWidescreenDistances)
        if (geometry->width >= d.width) height = d.height;
    geometry->height = height;
    geometry->extra_top = (height - 160) / 2;
    geometry->extra_bottom = height - 160 - geometry->extra_top;
}

}  // namespace

std::uint16_t widescreen_width(int distance) {
    const int last = static_cast<int>(std::size(kWidescreenDistances)) - 1;
    return kWidescreenDistances[std::clamp(distance, 0, last)].width;
}

void configure_widescreen(gbarecomp::RunOptions& options) {
    options.max_view_width = kWidescreenDistances[std::size(kWidescreenDistances) - 1].width;
    options.extended_view_init = install;
    options.extended_view_frame = frame;
    options.view_geometry = view_geometry;
}

}  // namespace kamo
