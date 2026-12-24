// Checks the graphics levels and what kamo.ini keeps of them. Needs no ROM and no window:
//   g++ -std=c++20 -Irecomp/src recomp/tests/graphics_test.cpp recomp/src/kamo_graphics.cpp -o graphics_test
#include <cstdio>
#include <string>

#include "kamo_graphics.h"
#include "kamo_settings.h"

using namespace kamo;

static int failures = 0;

static void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::fprintf(stderr, "FAILED: %s\n", what);
}

static std::string chosen(double plain, double hq2x = kNotMeasured, double hq4x = kNotMeasured) {
    return level_for(FrameCosts{plain, hq2x, hq4x});
}

int main() {
    check(chosen(1.5, 2.4, 4.0) == "max", "a fast PC gets Maximum");
    check(chosen(3, 5, 9) == "high", "HQ4x too slow: High");
    check(chosen(3, 5) == "high", "HQ4x not finished: High");
    check(chosen(6, 9) == "balanced", "HQ2x too slow: Balanced");
    check(chosen(10) == "balanced", "a plain picture only: Balanced");
    check(chosen(14) == "low", "every frame is too much: Low");
    check(chosen(kNotMeasured) == "low", "the plain run did not finish: Low");

    Settings old;  // a kamo.ini from before the levels
    old.filter = "hq3x";
    check_graphics(old);
    apply_graphics(old, true);
    check(old.graphics == "custom" && old.filter == "hq3x" && !old.half_rate, "old settings stay as they were");

    Settings s;
    s.graphics = "auto";
    apply_graphics(s, true);
    check(s.filter == "nearest" && !s.half_rate, "Automatic before any test is Balanced");
    s.measured_graphics = "max";
    apply_graphics(s, true);
    check(s.filter == "hq4x", "Automatic follows the test");
    check_graphics(s);
    check(s.graphics == "auto", "Automatic stays when its settings match");
    apply_graphics(s, false);
    check(s.filter == "nearest", "without the HQ library Automatic is Balanced");

    s.graphics = "low";
    apply_graphics(s, true);
    check(s.filter == "nearest" && s.half_rate, "Low draws half the frames");
    s.filter = "smooth";
    check_graphics(s);
    check(s.graphics == "custom" && s.filter == "smooth", "a level whose settings were edited is Custom");
    s.graphics = "nonsense";
    check_graphics(s);
    check(s.graphics == "custom", "an unknown level is Custom");

    for (const auto& level : kGraphicsLevels) {
        Settings each;
        each.graphics = level.id;
        apply_graphics(each, true);
        check_graphics(each);
        check(each.graphics == level.id, level.id);
    }
    if (!failures) std::puts("graphics levels: ok");
    return failures ? 1 : 0;
}
