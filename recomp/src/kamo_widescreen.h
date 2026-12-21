#pragma once
// True 16:9 widescreen for single player (issue #18): a 284x160 view whose margins show the room's
// own tiles, read from the room tilemaps the game already keeps in memory. Presentation only: the
// guest never sees the wider view, and every scene that is not a verified room is pillarboxed.

#include <cstdint>

namespace gbarecomp {
struct RunOptions;
}

namespace kamo {

// The view distances Options offers, all 16:9: the first keeps the GBA's 160 lines, the others
// show more of the room on every side (smaller pixels). 320x180 and 384x216 scale to 1080p and
// 1440p by a whole number. The game spawns objects about 32 pixels past the native screen, so the
// widest ones can show an object appear near the edge.
struct WidescreenDistance { std::uint16_t width, height; };
inline constexpr WidescreenDistance kWidescreenDistances[] = {{284, 160}, {320, 180}, {356, 200}, {384, 216}};

// The --view-width of distance `distance` (0 = nearest), clamped to the table.
std::uint16_t widescreen_width(int distance);

// Lets the game run wider than 240 (up to the widest distance) when --view-width asks for it, and
// installs the Kirby view policy. Never for netplay: every peer must see the same native view.
void configure_widescreen(gbarecomp::RunOptions& options);

}  // namespace kamo
