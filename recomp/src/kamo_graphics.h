#pragma once
// Graphics levels (Options > Picture): one choice that sets how much work a picture is for the PC,
// the image filter and how many frames are drawn. How the picture fills the screen, its colours
// and its scanlines are a matter of taste and stay as the player set them.

#include <string>

namespace kamo {

struct Settings;

struct GraphicsLevel {
    const char* id;      // kamo.ini key `graphics`
    const char* filter;  // Settings::filter
    bool half_rate;      // Settings::half_rate
};
// From the lightest to the heaviest. "auto" and "custom" are not levels: the first follows the
// performance test, the second leaves the two settings as the player chose them.
inline constexpr GraphicsLevel kGraphicsLevels[] = {
    {"low", "nearest", true},
    {"balanced", "nearest", false},
    {"high", "hq2x", false},
    {"max", "hq4x", false},
};

// The level called `id`, or nullptr ("auto", "custom", anything else).
const GraphicsLevel* graphics_level(const std::string& id);

// Without gbarecomp-hqx (`hqx` false) only the levels that need no HQ filter are there.
bool graphics_level_available(const GraphicsLevel& level, bool hqx);

// What "auto" stands for: the level the performance test chose, or Balanced before any test.
const GraphicsLevel& automatic_level(const Settings& settings, bool hqx);

// Sets the filter and the frames drawn for settings.graphics; "custom" changes nothing.
void apply_graphics(Settings& settings, bool hqx);

// A file whose filter or frames are not its level's (edited by hand) is "custom".
void check_graphics(Settings& settings);

// What one frame costs this PC, in milliseconds; at or over the limits below the test stops
// measuring, and a cost it did not measure is kNotMeasured.
inline constexpr double kNotMeasured = 1e9;
struct FrameCosts {
    double plain = kNotMeasured;
    double hq2x = kNotMeasured;
    double hq4x = kNotMeasured;
};
// A frame lasts 16.7 ms. An HQ filter must leave half of it free: the widest view doubles its cost.
inline constexpr double kFilterLimitMs = 8.0;
// Over this, drawing every frame leaves too little for the game's heaviest scenes.
inline constexpr double kPlainLimitMs = 12.0;
const char* level_for(const FrameCosts& costs);

}  // namespace kamo
