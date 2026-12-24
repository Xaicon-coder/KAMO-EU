#include "kamo_graphics.h"

#include "kamo_settings.h"

namespace kamo {

const GraphicsLevel* graphics_level(const std::string& id) {
    for (const auto& level : kGraphicsLevels)
        if (id == level.id) return &level;
    return nullptr;
}

bool graphics_level_available(const GraphicsLevel& level, bool hqx) {
    return hqx || std::string(level.filter).rfind("hq", 0) != 0;
}

const GraphicsLevel& automatic_level(const Settings& settings, bool hqx) {
    const GraphicsLevel* measured = graphics_level(settings.measured_graphics);
    return measured && graphics_level_available(*measured, hqx) ? *measured : *graphics_level("balanced");
}

void apply_graphics(Settings& settings, bool hqx) {
    const GraphicsLevel* level =
        settings.graphics == "auto" ? &automatic_level(settings, hqx) : graphics_level(settings.graphics);
    if (!level || !graphics_level_available(*level, hqx)) return;
    settings.filter = level->filter;
    settings.half_rate = level->half_rate;
}

void check_graphics(Settings& settings) {
    const GraphicsLevel* level =
        settings.graphics == "auto" ? &automatic_level(settings, true) : graphics_level(settings.graphics);
    if (!level || settings.filter != level->filter || settings.half_rate != level->half_rate)
        settings.graphics = "custom";
}

const char* level_for(const FrameCosts& costs) {
    if (costs.plain > kPlainLimitMs) return "low";
    if (costs.plain > kFilterLimitMs || costs.hq2x > kFilterLimitMs) return "balanced";
    return costs.hq4x > kFilterLimitMs ? "high" : "max";
}

}  // namespace kamo
