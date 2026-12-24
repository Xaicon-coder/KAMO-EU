#include "kamo_performance.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "kamo_graphics.h"
#include "kamo_update.h"  // executable_path

namespace kamo {

struct PerformanceTest::Impl {
    std::atomic<State> state{State::Running};
    std::atomic<bool> stop{false};
    std::atomic<float> progress{0};
    std::mutex lock;
    std::string level;
    std::thread worker;
};

PerformanceTest::State PerformanceTest::state() const { return impl_ ? impl_->state.load() : State::Idle; }
float PerformanceTest::progress() const { return impl_ ? impl_->progress.load() : 0; }
std::string PerformanceTest::level() const {
    if (!impl_) return {};
    std::lock_guard<std::mutex> g(impl_->lock);
    return impl_->level;
}

void PerformanceTest::cancel() {
    if (!impl_) return;
    impl_->stop = true;
    if (impl_->worker.joinable()) impl_->worker.join();
    impl_.reset();
}

#if defined(_WIN32)
namespace {

constexpr int kFrames = 600;            // the game's first ten seconds
constexpr double kStartupMs = 5000;     // loading the ROM and the filter's table, at most

enum class Run { Measured, TooSlow, Failed, Stopped };

// Runs the game once with HQ filter `hqx` (0 = none) and measures a frame. A run that would take
// longer than `limit_ms` a frame is ended early.
template <typename Progress>
Run run_game_once(const std::filesystem::path& rom, const std::filesystem::path& folder, int hqx, double limit_ms,
                  const std::atomic<bool>& stop, Progress&& progress, double& cost) {
    const auto exe = executable_path();
    const auto output = folder / "output.txt";
    if (exe.empty()) return Run::Failed;
    std::wstring line = L"\"" + exe.wstring() + L"\" --performance-test --rom \"" + rom.wstring() +
                        L"\" --window --uncapped --volume 0 --frames " + std::to_wstring(kFrames) + L" --save \"" +
                        (folder / "test.sav").wstring() + L"\" --state-dir \"" + folder.wstring() + L"\"";
    if (hqx) line += L" --linear-filter 1 --hqx " + std::to_wstring(hqx);

    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    const HANDLE out = CreateFileW(output.wstring().c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS,
                                   FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE) return Run::Failed;
    // The job ends the game with KAMO, however KAMO ends.
    const HANDLE job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (job) SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = out;
    PROCESS_INFORMATION pi{};
    const bool started = CreateProcessW(exe.wstring().c_str(), line.data(), nullptr, nullptr, TRUE,
                                        CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, folder.wstring().c_str(), &si, &pi);
    CloseHandle(out);
    if (!started) {
        if (job) CloseHandle(job);
        return Run::Failed;
    }
    if (job) AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);

    const double allowed = kStartupMs + kFrames * limit_ms;
    const ULONGLONG begin = GetTickCount64();
    Run result = Run::Measured;
    while (WaitForSingleObject(pi.hProcess, 50) == WAIT_TIMEOUT) {
        const double elapsed = double(GetTickCount64() - begin);
        progress(float(std::min(1.0, elapsed / allowed)));
        if (stop) result = Run::Stopped;
        else if (elapsed > allowed) result = Run::TooSlow;
        else continue;
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000);
        break;
    }
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (job) CloseHandle(job);
    if (result != Run::Measured) return result;
    if (code != 0) return Run::Failed;

    // "bounded_window start_frame=0 ... seconds=0.883744 ...": the frames only, not the start.
    std::ifstream in(output);
    for (std::string text; std::getline(in, text);) {
        const auto at = text.find(" seconds=");
        if (text.rfind("bounded_window", 0) != 0 || at == std::string::npos) continue;
        cost = std::strtod(text.c_str() + at + 9, nullptr) * 1000 / kFrames;
        if (cost > 0) return cost > limit_ms ? Run::TooSlow : Run::Measured;
    }
    return Run::Failed;
}

}  // namespace

bool PerformanceTest::available() { return true; }

void PerformanceTest::start(const std::filesystem::path& rom, bool hqx) {
    cancel();
    impl_ = std::make_shared<Impl>();
    impl_->worker = std::thread([impl = impl_.get(), rom, hqx] {  // cancel() joins it before impl_ goes
        std::error_code ec;
        const auto folder = std::filesystem::temp_directory_path(ec) /
                            ("kamo-performance-" + std::to_string(GetCurrentProcessId()));
        std::filesystem::create_directories(folder, ec);

        FrameCosts costs;
        struct Step { int hqx; double limit; double* cost; };
        const Step steps[] = {{0, kPlainLimitMs, &costs.plain},
                              {2, kFilterLimitMs, &costs.hq2x},
                              {4, kFilterLimitMs, &costs.hq4x}};
        const int count = hqx ? 3 : 1;
        Run run = Run::Measured;
        for (int i = 0; i < count && run == Run::Measured; ++i) {
            if (i > 0 && costs.plain > kFilterLimitMs) break;
            double cost = kNotMeasured;
            run = run_game_once(rom, folder, steps[i].hqx, steps[i].limit, impl->stop,
                                [&](float part) { impl->progress = (float(i) + part) / float(count); }, cost);
            if (run == Run::Measured) *steps[i].cost = cost;
            impl->progress = float(i + 1) / float(count);
        }
        std::filesystem::remove_all(folder, ec);
        if (run == Run::Failed || run == Run::Stopped) {
            if (run == Run::Failed) std::fprintf(stderr, "KAMO: the performance test could not run\n");
            impl->state = State::Failed;
            return;
        }
        // Without the HQ filters the choice ends at Balanced.
        const std::string level = level_for(costs);
        const auto shown = [](double ms) { return ms == kNotMeasured ? -1.0 : ms; };
        std::fprintf(stderr, "KAMO: performance test: plain %.2f, HQ2x %.2f, HQ4x %.2f ms a frame (-1: too slow or "
                             "not measured): %s\n",
                     shown(costs.plain), shown(costs.hq2x), shown(costs.hq4x), level.c_str());
        {
            std::lock_guard<std::mutex> g(impl->lock);
            impl->level = level;
        }
        impl->progress = 1;
        impl->state = State::Done;
    });
}

void prepare_performance_run() {
    _putenv_s("SDL_VIDEODRIVER", "dummy");
    _putenv_s("SDL_AUDIODRIVER", "dummy");
    _putenv_s("SDL_RENDER_DRIVER", "software");
    _putenv_s("SDL_DIRECTINPUT_ENABLED", "0");  // nobody plays: do not wait for controllers
    _putenv_s("GBARECOMP_DIAGNOSTICS_DIR", ".");
}
#else
bool PerformanceTest::available() { return false; }
void PerformanceTest::start(const std::filesystem::path&, bool) {}
void prepare_performance_run() {}
#endif

}  // namespace kamo
