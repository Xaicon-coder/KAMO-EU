// KAMO game host: runs the statically recompiled Kirby & The Amazing Mirror (Europe) on the
// GBARecomp runtime. The generated cartridge code is linked in at build time; the player
// supplies the ROM (not distributed). No BIOS is needed: the runtime boots the cartridge
// directly and services the BIOS calls itself.
//
// Online play uses GBARecomp's whole-session netplay: every peer runs all linked consoles
// and only input crosses the network (delay-sync or rollback). Up to four players.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <filesystem>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <SDL_hints.h>  // not SDL.h, which renames main()
#include <SDL_version.h>

#include "hq2x_filter.h"
#include "kamo_controllers.h"
#include "kamo_frontend.h"
#include "kamo_game.h"
#include "kamo_game_menu.h"
#include "kamo_gpu.h"
#include "kamo_performance.h"
#include "kamo_settings.h"
#include "kamo_update.h"
#include "kamo_widescreen.h"
#include "mobile_platform.h"
#include "player_config.h"
#include "runtime.h"

#if defined(_WIN32)
// On a PC with an integrated and a dedicated GPU (most gaming laptops), the NVIDIA and AMD
// drivers give an application the integrated one unless its executable exports these. The
// player can still choose in Options > Display and sound (kamo_gpu.h) or in Windows Settings.
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace {

// ---- crash notes ----------------------------------------------------------------------------
// A KAMO that dies mid-match leaves the others waiting with no word of why (a 3-player test lost
// one player that way). netplay/crash.log next to KAMO.exe gets one line per crash: the
// exception code and where it happened (module + offset), or the reason of a std::terminate.
#if defined(_WIN32)
std::filesystem::path g_crash_log;

void crash_note(const char* text) {
    if (g_crash_log.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(g_crash_log.parent_path(), ec);
    if (FILE* out = _wfopen(g_crash_log.c_str(), L"a")) {
        const std::time_t now = std::time(nullptr);
        char stamp[32] = {};
        std::tm tm{};
        localtime_s(&tm, &now);
        std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &tm);
        std::fprintf(out, "%s  KAMO %s: %s\n", stamp, KAMO_VERSION, text);
        std::fclose(out);
    }
    std::fprintf(stderr, "KAMO crash: %s\n", text);
}

LONG WINAPI on_crash(EXCEPTION_POINTERS* info) {
    char line[400];
    const auto* rec = info ? info->ExceptionRecord : nullptr;
    const void* at = rec ? rec->ExceptionAddress : nullptr;
    char module[MAX_PATH] = "?";
    std::uintptr_t offset = 0;
    HMODULE base = nullptr;
    if (at && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                 static_cast<LPCSTR>(at), &base) && base) {
        GetModuleFileNameA(base, module, sizeof(module));
        offset = reinterpret_cast<std::uintptr_t>(at) - reinterpret_cast<std::uintptr_t>(base);
    }
    const char* name = std::strrchr(module, '\\');
    std::snprintf(line, sizeof(line), "crash: exception 0x%08lX at %s+0x%llX%s",
                  rec ? static_cast<unsigned long>(rec->ExceptionCode) : 0ul, name ? name + 1 : module,
                  static_cast<unsigned long long>(offset),
                  rec && rec->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && rec->NumberParameters >= 2
                      ? (rec->ExceptionInformation[0] ? " (write)" : " (read)") : "");
    crash_note(line);
    return EXCEPTION_CONTINUE_SEARCH;
}

void on_terminate() {
    std::string why = "crash: std::terminate";
    if (const auto e = std::current_exception()) {
        try { std::rethrow_exception(e); }
        catch (const std::exception& x) { why += std::string(": ") + x.what(); }
        catch (...) { why += ": unknown exception"; }
    }
    crash_note(why.c_str());
    std::abort();
}

void install_crash_notes(const std::filesystem::path& dir) {
    g_crash_log = dir / "netplay" / "crash.log";
    SetUnhandledExceptionFilter(on_crash);
    std::set_terminate(on_terminate);
}
#else
void install_crash_notes(const std::filesystem::path&) {}
void crash_note(const char*) {}
#endif

// Exit code of a menu child whose game ended: the parent opens the menu again.
constexpr int kBackToMenu = 42;
constexpr const char* kMenuChild = "--menu-child";

// Removes `flag` and its value from args; returns the value, or empty.
std::string take_value(std::vector<std::string>& args, const char* flag) {
    for (std::size_t i = 1; i + 1 < args.size(); ++i) {
        if (args[i] != flag) continue;
        std::string value = args[i + 1];
        args.erase(args.begin() + i, args.begin() + i + 2);
        return value;
    }
    return {};
}

std::string utf8_path(const std::filesystem::path& p) {
    const auto u8 = p.u8string();
    return std::string(u8.begin(), u8.end());
}

// The game's save and save-state slots live in KAMO's own saves/ folder, not next to the ROM, so
// they stay put when the ROM moves and the uninstaller can ask about them. The first time, the
// save and slots that sat next to the ROM are copied in (the originals are left where they were).
// An explicit --save / --state-dir still wins.
void use_saves_folder(std::vector<std::string>& args, const std::filesystem::path& dir) {
    const auto has = [&](const char* flag) { return std::find(args.begin(), args.end(), flag) != args.end(); };
    const auto saves = dir / "saves";
    const auto save = saves / "kirby-amazing-mirror.sav";
    const auto states = saves / "states";
    std::error_code ec;
    std::filesystem::create_directories(states, ec);
    if (ec) {
        std::fprintf(stderr, "KAMO: cannot create %s (%s); saving next to the ROM\n",
                     utf8_path(saves).c_str(), ec.message().c_str());
        return;
    }
    std::filesystem::path rom;
    if (const auto it = std::find(args.begin(), args.end(), "--rom"); it != args.end() && it + 1 != args.end())
        rom = std::filesystem::u8path(*(it + 1));
    if (!rom.empty() && !std::filesystem::exists(save, ec)) {
        auto old = rom;
        if (std::filesystem::exists(old.replace_extension(".sav"), ec) &&
            std::filesystem::copy_file(old, save, ec))
            std::fprintf(stderr, "KAMO: copied the save next to the ROM into %s\n", utf8_path(save).c_str());
        for (int slot = 1; slot <= 9; ++slot) {
            auto from = rom;
            from.replace_extension(".state" + std::to_string(slot));
            const auto to = states / ("state" + std::to_string(slot));
            if (std::filesystem::exists(from, ec) && !std::filesystem::exists(to, ec))
                std::filesystem::copy_file(from, to, ec);
        }
    }
    if (!has("--save") && !has("--save-path")) {
        args.push_back("--save");
        args.push_back(utf8_path(save));
    }
    if (!has("--state-dir")) {
        args.push_back("--state-dir");
        args.push_back(utf8_path(states));
    }
}

// SDL knows the common gamepads (Xbox, PlayStation, Switch and many more). A generic or older
// one it does not know works as a gamepad once its mapping line is in gamecontrollerdb.txt next
// to KAMO.exe (the community SDL_GameControllerDB format; KAMO ships none). Read when SDL opens
// gamepads, by the menu and by the game alike. An SDL_GAMECONTROLLERCONFIG_FILE already set wins.
// False when the folder has none.
bool use_gamepad_mappings(const std::filesystem::path& dir) {
    std::error_code ec;
    const auto db = dir / "gamecontrollerdb.txt";
    if (!std::filesystem::is_regular_file(db, ec)) return false;
    if (SDL_SetHintWithPriority(SDL_HINT_GAMECONTROLLERCONFIG_FILE, utf8_path(db).c_str(), SDL_HINT_DEFAULT))
        std::fprintf(stderr, "KAMO: gamepad mappings from %s\n", utf8_path(db).c_str());
    return true;
}

bool take_flag(std::vector<std::string>& args, const char* flag) {
    const auto before = args.size();
    std::erase(args, std::string(flag));
    return args.size() != before;
}

// Command-line runs (tests, tools, explicit ROM) skip the menu.
bool wants_menu(const std::vector<std::string>& args) {
    for (std::size_t i = 1; i < args.size(); ++i) {
        const auto& a = args[i];
        if (a == "--no-menu" || a == "--rom" || a == "--frames" || a == "--steps" || a == "--no-window" ||
            a == "--tcp" || a == "--load-state" || a == "--help" || a == "-h" || a.rfind("--dump", 0) == 0)
            return false;
    }
    return true;
}

#if defined(_WIN32)
// KAMO.exe is a window application, so Windows opens no console for it. Started from a terminal
// (development, tests) its messages still go there: unless they are already redirected to a file
// or pipe, write them to the console of the process that started KAMO, if it has one.
void attach_parent_console() {
    const auto unset = [](DWORD which) {
        const HANDLE h = GetStdHandle(which);
        return h == nullptr || h == INVALID_HANDLE_VALUE;
    };
    const bool out = unset(STD_OUTPUT_HANDLE), err = unset(STD_ERROR_HANDLE);
    if (!out && !err) return;
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
    if (out) std::freopen("CONOUT$", "w", stdout);
    if (err) std::freopen("CONOUT$", "w", stderr);
}
#endif

// RecompLauncher owns {install}/recompdata and passes it in RECOMPLAUNCHER_DATA. Copy known player
// data once from the old portable/exe directory, but never overwrite anything already in {data}.
void migrate_player_data(const std::filesystem::path& old_dir, const std::filesystem::path& dir) {
    static const char* const kFiles[] = {"kamo.ini", "rom.cfg", "keybinds.ini", "input.ini"};
    static const char* const kFolders[] = {"saves", "netplay"};
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    for (const char* name : kFiles) {
        const auto from = old_dir / name, to = dir / name;
        if (!std::filesystem::exists(to, ec) && std::filesystem::is_regular_file(from, ec))
            std::filesystem::copy_file(from, to, ec);
    }
    for (const char* name : kFolders) {
        const auto from = old_dir / name, to = dir / name;
        if (std::filesystem::is_directory(from, ec) && !std::filesystem::exists(to, ec))
            std::filesystem::copy(from, to, std::filesystem::copy_options::recursive, ec);
    }
}

// --check: whether this copy of KAMO is complete. Opens no window and writes no file; needs no ROM.
// Getting here already means that every DLL KAMO.exe imports was found. tools/kamo_check_package.ps1
// runs it on the packaged KAMO.
int check_copy(const std::filesystem::path& app_dir) {
    int missing = 0;
    const auto report = [&missing](bool ok, const std::string& what) {
        std::printf("%s %s\n", ok ? "ok     " : "MISSING", what.c_str());
        if (!ok) ++missing;
    };
    std::printf("KAMO %s\n", KAMO_VERSION);
    SDL_version sdl{};
    SDL_GetVersion(&sdl);
    report(sdl.major == 2, "SDL " + std::to_string(sdl.major) + "." + std::to_string(sdl.minor) + "." +
                               std::to_string(sdl.patch));
    std::uint8_t black[3 * 3 * 3] = {};
    report(gbarecomp::Hq2xFilter().apply(black, 3, 3, 2), "HQ2x-HQ4x filter library");
    for (const char* file : {"fonts/LatoLatin-Regular.ttf", "fonts/LatoLatin-Bold.ttf", "kamo/logo.png",
                             "kamo/icon.png", "kamo/menu/hero.png", "kamo/menu/scene.png", "kamo/menu/button.png",
                             "kamo/menu/wing-left.png", "kamo/menu/wing-right.png",
                             "kamo/menu/game-menu-theme.ini"}) {
        std::error_code ec;
        const auto size = std::filesystem::file_size(app_dir / "assets" / file, ec);
        report(!ec && size > 0, std::string("assets/") + file);
    }
    return missing ? 1 : 0;
}

int kamo_main(int argc, char** argv) {
#if defined(_WIN32)
    attach_parent_console();
#endif
    gbarecomp::RunOptions options;
    options.builtin_game_name = "KAMO";
    options.builtin_rom_sha1 = kamo::kRomSha1;
    options.launcher_region = "Europe";
#if !defined(_WIN32)
    // Settings and assets live next to the executable. Started through PATH or a symlink,
    // argv[0] does not lead there, so the folder comes from the executable itself. On Android
    // both are in the app's private files folder, which SDL_main made the current one.
#if defined(__ANDROID__)
    static const std::string self_dir = std::filesystem::current_path().string();
#else
    static const std::string self_dir = kamo::executable_path().parent_path().string();
#endif
    if (!self_dir.empty()) options.config_dir = self_dir.c_str();
#endif
    // Where KAMO's own files are (assets, libraries, uninstaller)...
    const auto app_dir = gbarecomp::player_config_directory(options, argv[0]);
    if (argc == 2 && std::strcmp(argv[1], "--check") == 0) return check_copy(app_dir);
    // ...and where the player's are: the same folder, unless RecompLauncher gives another.
    auto dir = app_dir;
    if (const char* data = std::getenv("RECOMPLAUNCHER_DATA"); data && *data) {
        dir = std::filesystem::absolute(std::filesystem::u8path(data)).lexically_normal();
        if (dir != app_dir) migrate_player_data(app_dir, dir);
        // The runtime reads keybinds.ini and input.ini from config_dir: the files the menu writes.
        static std::string data_dir;
        data_dir = utf8_path(dir);
        options.config_dir = data_dir.c_str();
    }
    install_crash_notes(dir);

#if defined(__ANDROID__)
    const auto android_rom = dir / "roms" / "kirby-amazing-mirror-europe.gba";
    if (kamo::check_rom(android_rom).empty())
        kamo::save_rom_path(dir, android_rom);
#endif

    if (!use_gamepad_mappings(dir) && dir != app_dir) use_gamepad_mappings(app_dir);
    // Before any window: the graphics device chosen in Options (the menu and the game).
    kamo::apply_gpu_choice(kamo::load_settings(dir).gpu, false);

    auto netplay = kamo::make_netplay_launch();
    std::vector<std::string> args(argv, argv + argc);
    const bool menu_child = take_flag(args, kMenuChild);
    // The performance test's own run of the game (kamo_performance.h): unseen, unheard, and away
    // from the player's saves.
    const bool performance_run = take_flag(args, kamo::kPerformanceTestFlag);
    if (performance_run) kamo::prepare_performance_run();
    else if (std::find(args.begin(), args.end(), "--no-window") == args.end()) kamo::check_controller_search();
    // --use-rom <file>: RecompLauncher hands over the player's ROM; KAMO keeps it and opens its menu.
    const std::string handed_rom = take_value(args, "--use-rom");
    if (!handed_rom.empty() && kamo::check_rom(std::filesystem::u8path(handed_rom)).empty())
        kamo::save_rom_path(dir, std::filesystem::u8path(handed_rom));
    // --continue-online: resume the newest saved online match (command-line netplay).
    for (auto it = args.begin() + 1; it != args.end(); ++it) {
        if (*it != "--continue-online") continue;
        args.erase(it);
        const auto saved = kamo::newest_online_save(dir);
        if (saved.empty()) {
            std::fprintf(stderr, "KAMO: no saved online match in netplay/; starting a new one\n");
        } else {
            std::fprintf(stderr, "KAMO: continuing online match %s\n", saved.string().c_str());
            args.push_back("--netplay-resume");
            args.push_back(saved.string());
        }
        break;
    }
    const bool menu = wants_menu(args);
    std::erase(args, std::string("--no-menu"));
    try {
        gbarecomp::parse_gba_netplay_arguments(args, *netplay);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "KAMO: %s\n", e.what());
        return 2;
    }
    options.netplay = netplay;

    if (menu && !netplay->enabled && !kamo::run_frontend(args, options, dir, app_dir)) return 0;
    if (netplay->enabled) kamo::prepare_online_controllers();

    // --hqx 2|3|4: the HQx image filter (Options > Display and sound passes it). The runtime does
    // not know the flag, so KAMO takes it out. It only changes the picture this PC presents, after
    // the consoles drew the frame.
    std::string hqx;
    for (std::string v; !(v = take_value(args, "--hqx")).empty();) hqx = v;  // the last one wins
    if (!hqx.empty()) {
        const unsigned factor = hqx == "2" ? 2 : hqx == "3" ? 3 : hqx == "4" ? 4 : 0;
        // The first filtered frame loads gbarecomp-hqx.dll and builds its 64 MB colour table: do
        // it now, not in the first frames of the game or of an online match.
        std::uint8_t black[3 * 3 * 3] = {};
        if (!factor)
            std::fprintf(stderr, "KAMO: invalid --hqx value \"%s\" (expected 2, 3 or 4); using the normal picture\n",
                         hqx.c_str());
        else if (gbarecomp::Hq2xFilter().apply(black, 3, 3, factor))
            gbarecomp::set_hqx_scale(factor);
        else
            std::fprintf(stderr, "KAMO: --hqx %s: the HQx filter is not available; using the normal picture\n",
                         hqx.c_str());
    }

#if !defined(GBARECOMP_HAVE_BIOS_RECOMP)
    // No BIOS code is linked: always boot without a BIOS image, even if one is named.
    for (std::size_t i = 1; i < args.size();) {
        if (args[i] == "--bios" && i + 1 < args.size()) args.erase(args.begin() + i, args.begin() + i + 2);
        else ++i;
    }
    args.push_back("--bios");
    args.emplace_back();
#endif

    if (!performance_run) use_saves_folder(args, dir);
    // The runtime's own default is full volume, which is very loud: without --volume (started
    // without the menu) use the player's setting, 10% unless they changed it.
    if (std::find(args.begin(), args.end(), "--volume") == args.end()) {
        args.push_back("--volume");
        args.push_back(std::to_string(kamo::load_settings(dir).volume));
    }
#if defined(__ANDROID__)
    // The performance test's program has no Java, which the menu asks for the system's language.
    if (!performance_run)
#endif
    kamo::setup_game_menu(options, dir, app_dir);
    // Alone the view may widen (Options or the in-game menu's True widescreen; --view-width sets
    // the starting width, 240 without it). Online it stays native.
    if (!netplay->enabled) kamo::configure_widescreen(options);
    std::vector<char*> kept;
    kept.reserve(args.size() + 1);
    for (auto& a : args) kept.push_back(a.data());
    kept.push_back(nullptr);
    const int result = gbarecomp::run_game(int(args.size()), kept.data(), options);
    // An online match from the menu is over: close its room on the lobby server. Without this
    // the room stayed listed until KAMO quit, since this process outlives the match (below).
    kamo::close_online(result);
    if (!menu) return result;
#if defined(__ANDROID__)
    return result;  // the app's process cannot start itself again: back to KAMO's first screen
#endif
    // Leaving the game returns to KAMO's menu. The menu runs in a fresh process (the game
    // runtime is not built to start twice in one process); this first process waits, so a
    // launcher keeps tracking KAMO, and starts the menu again each time a game ends.
    if (menu_child) return kBackToMenu;
    for (;;) {
        const int code = kamo::run_self_and_wait(kMenuChild);
        if (code != kBackToMenu) {
            // A menu child that did not return normally (0) died: say so, with its exit code.
            if (code != 0) {
                char line[96];
                std::snprintf(line, sizeof(line), "KAMO closed unexpectedly (exit code 0x%08X)", unsigned(code));
                crash_note(line);
            }
            return code < 0 ? result : code;
        }
    }
}

}  // namespace

#if defined(__ANDROID__)
// GBARecomp's Android shell starts this on SDL's thread, with no arguments. The runtime's own
// setup enters the app's files folder (settings, saves, assets, the ROM the first screen
// imported) and names the packaged game.toml; the game then needs a far larger stack than a Java
// thread has, as the desktop builds reserve.
extern "C" int SDL_main(int argc, char** argv);
extern "C" int SDL_main(int argc, char** argv) {
    std::vector<std::string> args(argv, argv + argc);
    gbarecomp::MobileProcessOptions mobile;
    mobile.game_config = "variants/b8kp/game.toml";
    mobile.program_name = "./KAMO";
    gbarecomp::mobile_prepare_process(args, mobile);
    // Meant for recomp-ui's launcher, which KAMO does not use: the runtime itself refuses it, and
    // the game would end as soon as it starts.
    std::erase(args, std::string("--no-launcher"));
    std::vector<char*> list;
    list.reserve(args.size() + 1);
    for (auto& a : args) list.push_back(a.data());
    list.push_back(nullptr);
    return gbarecomp::mobile_run_with_stack(kamo_main, int(args.size()), list.data());
}

// The performance test's program (kamo_performance_android.c) starts the game here: in its own
// process, in the folder the test made for it, with neither SDL's activity nor Java.
extern "C" __attribute__((visibility("default"))) int kamo_performance_main(int argc, char** argv) {
    return gbarecomp::mobile_run_with_stack(kamo_main, argc, argv);
}
#else
int main(int argc, char** argv) { return kamo_main(argc, argv); }
#endif
