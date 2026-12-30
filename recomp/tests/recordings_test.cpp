// Checks which recordings KAMO removes. Needs no ROM and no window:
//   g++ -std=c++20 -Irecomp/src recomp/tests/recordings_test.cpp recomp/src/kamo_recordings.cpp -o recordings_test
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "kamo_recordings.h"

namespace fs = std::filesystem;

static int failures = 0;

static void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::fprintf(stderr, "FAILED: %s\n", what);
}

int main() {
    const auto dir = fs::temp_directory_path() /
        ("kamo-recordings-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(kamo::remove_old_recordings(dir) == 0, "no folder, nothing to remove");

    const auto replays = dir / "diagnostics" / "replays";
    fs::create_directories(replays);
    const auto add = [&](const char* name, int days) {
        std::ofstream(replays / name) << "x";
        fs::last_write_time(replays / name, fs::file_time_type::clock::now() - std::chrono::hours(24 * days));
    };
    add("KAMO-20261201-184003-9656-000001.replay", 8);
    add("KAMO-20261201-184003-9656-000001.replay.state", 8);
    add("KAMO-20261228-184003-9656-000001.replay", 6);
    add("KAMO-notes.txt", 30);
    add("mine.replay", 30);

    check(kamo::remove_old_recordings(dir) == 2, "the old recording and its state go");
    check(!fs::exists(replays / "KAMO-20261201-184003-9656-000001.replay"), "the old recording is gone");
    check(fs::exists(replays / "KAMO-20261228-184003-9656-000001.replay"), "a recent recording stays");
    check(fs::exists(replays / "KAMO-notes.txt") && fs::exists(replays / "mine.replay"), "other files stay");

    fs::remove_all(dir);
    if (!failures) std::puts("recordings_test: ok");
    return failures ? 1 : 0;
}
