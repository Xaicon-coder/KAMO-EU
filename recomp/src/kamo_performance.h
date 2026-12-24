#pragma once
// The performance test: what one frame of the real game costs this PC. It runs KAMO.exe again
// (--performance-test, main.cpp) for the game's first seconds as fast as it can, with no window and
// no sound, first with the plain picture and then with the HQ filters, and stops as soon as a run
// is too slow. It never touches the player's saves. Windows and Android; on Android the game runs
// without its window from a small program in the app (kamo_performance_android.cpp).

#include <atomic>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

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

enum class PerformanceRun { Measured, TooSlow, Failed, Stopped };

// The seconds the game's frames took, from what it printed at the end; 0 when it did not finish.
double seconds_reported(const std::filesystem::path& output);

#if !defined(_WIN32)
// Runs `command` in `folder`, its output in output.txt there, for `allowed_ms` at most.
PerformanceRun run_measured(const std::vector<std::string>& command, const std::filesystem::path& folder,
                            double allowed_ms, const std::atomic<bool>& stop,
                            const std::function<void(float)>& progress, double& seconds);
#endif

// In the process the test starts, before SDL: no window, no sound, and the runtime's diagnostic
// files in the current folder, which the test deletes.
void prepare_performance_run();

}  // namespace kamo
