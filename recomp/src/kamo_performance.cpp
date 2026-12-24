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
#else
#include <cerrno>
#include <chrono>
#include <csignal>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#if defined(__ANDROID__)
#include <dlfcn.h>
#endif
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

using Run = PerformanceRun;

double seconds_reported(const std::filesystem::path& output) {
    // "bounded_window start_frame=0 ... seconds=0.883744 ..." (bounded_run without a window): the
    // frames only, not the start.
    std::ifstream in(output);
    for (std::string text; std::getline(in, text);) {
        const auto at = text.find(" seconds=");
        if ((text.rfind("bounded_window", 0) == 0 || text.rfind("bounded_run", 0) == 0) && at != std::string::npos)
            return std::strtod(text.c_str() + at + 9, nullptr);
    }
    return 0;
}

#if defined(_WIN32)
namespace {

constexpr int kFrames = 600;            // the game's first ten seconds
constexpr double kStartupMs = 5000;     // loading the ROM and the filter's table, at most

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

    cost = seconds_reported(output) * 1000 / kFrames;
    if (cost > 0) return cost > limit_ms ? Run::TooSlow : Run::Measured;
    return Run::Failed;
}

}  // namespace

void prepare_performance_run() {
    _putenv_s("SDL_VIDEODRIVER", "dummy");
    _putenv_s("SDL_AUDIODRIVER", "dummy");
    _putenv_s("SDL_RENDER_DRIVER", "software");
    _putenv_s("SDL_DIRECTINPUT_ENABLED", "0");  // nobody plays: do not wait for controllers
    _putenv_s("GBARECOMP_DIAGNOSTICS_DIR", ".");
}
#else
PerformanceRun run_measured(const std::vector<std::string>& command, const std::filesystem::path& folder,
                            double allowed_ms, const std::atomic<bool>& stop,
                            const std::function<void(float)>& progress, double& seconds) {
    const auto output = folder / "output.txt";
    std::vector<char*> argv;
    for (const auto& a : command) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);
    const std::string dir = folder.string();
    const int out = open(output.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (out < 0) return Run::Failed;
    // The child ends itself after the allowed time, should KAMO end before it.
    const unsigned alarm_s = unsigned(allowed_ms / 1000) + 2;
    const pid_t pid = fork();
    if (pid == 0) {  // only async-signal-safe calls until the game replaces this copy of KAMO
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, nullptr);
        signal(SIGALRM, SIG_DFL);
        alarm(alarm_s);
        if (chdir(dir.c_str()) != 0 || dup2(out, STDOUT_FILENO) < 0 || dup2(out, STDERR_FILENO) < 0) _exit(126);
        execv(argv[0], argv.data());
        _exit(127);
    }
    close(out);
    if (pid < 0) return Run::Failed;

    using Clock = std::chrono::steady_clock;
    const auto begin = Clock::now();
    Run result = Run::Measured;
    int status = 0;
    for (;;) {
        const pid_t ended = waitpid(pid, &status, WNOHANG);
        if (ended == pid) break;
        if (ended < 0 && errno != EINTR) return Run::Failed;
        const double elapsed = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
        progress(float(std::min(1.0, elapsed / allowed_ms)));
        if (stop) result = Run::Stopped;
        else if (elapsed > allowed_ms) result = Run::TooSlow;
        if (result != Run::Measured) {
            kill(pid, SIGKILL);
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
            return result;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) return Run::Failed;
    seconds = seconds_reported(output);
    return seconds > 0 ? Run::Measured : Run::Failed;
}

void prepare_performance_run() {
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    setenv("SDL_AUDIODRIVER", "dummy", 1);
    setenv("GBARECOMP_DIAGNOSTICS_DIR", ".", 1);
}

#if defined(__ANDROID__)
namespace {

constexpr int kFrames = 600;            // the game's first ten seconds
constexpr double kStartupMs = 5000;     // loading the ROM, at most

// The folder Android unpacked the app's libraries into: the only one it may run a program from.
std::filesystem::path library_folder() {
    Dl_info info{};
    if (!dladdr(reinterpret_cast<const void*>(&prepare_performance_run), &info) || !info.dli_fname) return {};
    return std::filesystem::path(info.dli_fname).parent_path();
}

// The app's process cannot start itself again, so a small program in the app loads the same
// libmain.so (kamo_performance_android.c). It has no Java and no window: the game runs headless,
// where every frame is still drawn, and only its last scaling to the screen, the GPU's work, is
// left out. There are no HQ filters to measure here.
Run run_game_once(const std::filesystem::path& rom, const std::filesystem::path& folder, int, double limit_ms,
                  const std::atomic<bool>& stop, const std::function<void(float)>& progress, double& cost) {
    const auto libraries = library_folder();
    if (libraries.empty()) return Run::Failed;
    double seconds = 0;
    const Run run = run_measured({(libraries / "libkamo_performance.so").string(),
                                  (std::filesystem::current_path() / "variants" / "b8kp" / "game.toml").string(),
                                  kPerformanceTestFlag, "--rom", rom.string(), "--no-window",
                                  "--volume", "0", "--frames", std::to_string(kFrames), "--save",
                                  (folder / "test.sav").string(), "--state-dir", folder.string()},
                                 folder, kStartupMs + kFrames * limit_ms, stop, progress, seconds);
    if (run != Run::Measured) return run;
    cost = seconds * 1000 / kFrames;
    return cost > limit_ms ? Run::TooSlow : Run::Measured;
}

}  // namespace
#endif
#endif

#if defined(_WIN32) || defined(__ANDROID__)
bool PerformanceTest::available() { return true; }

void PerformanceTest::start(const std::filesystem::path& rom, bool hqx) {
    cancel();
    impl_ = std::make_shared<Impl>();
    impl_->worker = std::thread([impl = impl_.get(), rom, hqx] {  // cancel() joins it before impl_ goes
        std::error_code ec;
#if defined(_WIN32)
        const auto folder = std::filesystem::temp_directory_path(ec) /
                            ("kamo-performance-" + std::to_string(GetCurrentProcessId()));
#else
        const auto folder = std::filesystem::current_path(ec) / "performance-test";  // the app's own files
        std::filesystem::remove_all(folder, ec);
#endif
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
#else
bool PerformanceTest::available() { return false; }
void PerformanceTest::start(const std::filesystem::path&, bool) {}
#endif

}  // namespace kamo
