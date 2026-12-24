// Checks how the performance test runs its game outside Windows, with shell scripts in its place:
//   g++ -std=c++20 -Irecomp/src recomp/tests/performance_test.cpp recomp/src/kamo_performance.cpp
//     recomp/src/kamo_graphics.cpp recomp/src/kamo_update.cpp -pthread -o performance_test
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

#include "kamo_performance.h"

using namespace kamo;

static int failures = 0;

static void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::fprintf(stderr, "FAILED: %s\n", what);
}

int main() {
    const auto folder = std::filesystem::temp_directory_path() / "kamo-performance-check";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    std::atomic<bool> stop{false};
    double seconds = 0;
    const auto run = [&](const std::string& script, double allowed_ms) {
        seconds = 0;
        return run_measured({"/bin/sh", "-c", script}, folder, allowed_ms, stop, [](float) {}, seconds);
    };
    using R = PerformanceRun;
    check(run("echo starting; echo 'bounded_run start_frame=0 end_frame=600 seconds=0.75 guest_fps=800'", 5000) ==
              R::Measured && seconds == 0.75, "the seconds the game reports");
    check(run("echo 'bounded_window start_frame=0 seconds=1.5 x'", 5000) == R::Measured && seconds == 1.5,
          "with a window");
    check(run("echo hello > here.txt; echo 'bounded_run a seconds=1 b'", 5000) == R::Measured &&
              std::filesystem::exists(folder / "here.txt"), "the game runs in its own folder");
    check(run("echo 'bounded_run a seconds=1 b'; exit 3", 5000) == R::Failed, "a game that fails");
    check(run("kill -SEGV $$", 5000) == R::Failed, "a game that crashes");
    check(run("echo nothing", 5000) == R::Failed, "a game that reports nothing");
    check(run_measured({"/no/such/program"}, folder, 5000, stop, [](float) {}, seconds) == R::Failed, "no program");

    const auto begin = std::chrono::steady_clock::now();
    check(run("exec sleep 20", 300) == R::TooSlow, "a game that is too slow");
    std::thread later([&] { std::this_thread::sleep_for(std::chrono::milliseconds(200)); stop = true; });
    check(run("exec sleep 20", 15000) == R::Stopped, "the player skips the test");
    later.join();
    check(std::chrono::steady_clock::now() - begin < std::chrono::seconds(5), "both end at once");
    std::filesystem::remove_all(folder);
    if (failures == 0) std::puts("performance test: ok");
    return failures ? 1 : 0;
}
