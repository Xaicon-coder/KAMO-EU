#pragma once
// The performance test: what one frame of the real game costs this PC. It runs KAMO.exe again
// (--performance-test, main.cpp) for the game's first seconds as fast as it can, with no window and
// no sound, first with the plain picture and then with the HQ filters, and stops as soon as a run
// is too slow. It never touches the player's saves. Windows only.

#include <filesystem>
#include <memory>
#include <string>

namespace kamo {

inline constexpr const char* kPerformanceTestFlag = "--performance-test";

class PerformanceTest {
public:
    enum class State { Idle, Running, Done, Failed };

    static bool available();  // this system can run it

    // Starts in the background. `hqx`: the HQ filters are there to be measured.
    void start(const std::filesystem::path& rom, bool hqx);
    void cancel();            // back to Idle; ends the running game
    State state() const;
    float progress() const;   // 0..1
    std::string level() const;  // once Done: an id of kGraphicsLevels

    ~PerformanceTest() { cancel(); }

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};

// In the process the test starts, before SDL: no window, no sound, and the runtime's diagnostic
// files in the current folder, which the test deletes.
void prepare_performance_run();

}  // namespace kamo
