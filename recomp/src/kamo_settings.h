#pragma once
// Player settings kept by KAMO's menu in kamo.ini next to KAMO.exe.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace kamo {

// A path as UTF-8 text (C++20 u8string is char8_t).
inline std::string utf8(const std::filesystem::path& p) {
    const auto s = p.u8string();
    return std::string(s.begin(), s.end());
}

struct Settings {
    std::string name;          // online display name
    std::string language = "auto";  // en, es, it, fr or de (kamo_language.h); auto = the system's
    int scale = 3;             // window size, times the 240x160 screen
    int fullscreen = 0;        // 0 windowed, 1 borderless, 2 exclusive
    bool show_fps = false;     // frames per second in a corner
    bool enhanced_audio = false;  // the runtime's high-precision mix
    int colors = 0;            // screen colors: 0 vivid, 1 GBA, 2 GBA SP front light, 3 GBA SP backlight
    int scanlines = 0;         // 0 off, 1 light, 2 medium, 3 strong
    bool stretch = false;      // picture stretched over the whole window or screen, no bars
    bool widescreen = false;   // alone: a 16:9 view that shows more of each room (beta)
    int widescreen_distance = 0;  // index into kWidescreenDistances: 0 nearest, higher shows more
    int volume = 10;           // 0..100; low by default, the game is loud
    std::string filter = "nearest";  // image filter: nearest, smooth, hq2x, hq3x or hq4x
    bool half_rate = false;    // alone: draw one frame of every two, for a slow PC
    // The graphics level that set `filter` and `half_rate` (kamo_graphics.h): auto, low, balanced,
    // high, max or custom. A kamo.ini from before the levels reads as custom: nothing changes in it.
    std::string graphics = "custom";
    std::string measured_graphics;  // the level the performance test chose; empty = never run
    bool ask_updates = false;  // a new version waits for the player's OK instead of installing itself
    bool record_games = false; // alone: keep recordings for a bug report (kamo_recordings.h)
    std::string gpu = "auto";  // graphics device: auto, integrated or software (kamo_gpu.h)
    int input_delay = 0;      // online input delay in frames; 0 = automatic from the ping
    std::string kirby_color;   // online: this player's Kirby colour, "RRGGBB"; empty = original
    bool show_names = false;   // online: players' names above their Kirbys (beta, off by default)
    bool copy_online_progress = true;  // online: a saved match's progress goes to the single-player save
    bool lan = false;          // Play online opens on LAN / Direct IP rooms
    std::string lan_host;      // the last LAN / Direct IP address joined, "ip:port"
    bool first_run = false;    // never saved: KAMO has not written a kamo.ini nor played here yet
};

Settings load_settings(const std::filesystem::path& dir);
void save_settings(const std::filesystem::path& dir, const Settings& settings);

// rom.cfg: the path of the player's ROM, shared with the runtime.
std::filesystem::path load_rom_path(const std::filesystem::path& dir);
void save_rom_path(const std::filesystem::path& dir, const std::filesystem::path& rom);

// Empty when `rom` is the supported dump, otherwise the reason it is not.
std::string check_rom(const std::filesystem::path& rom);

// Keyboard keys of the GBA buttons, kept in keybinds.ini [player1] (SDL key names).
struct KeyBinding {
    const char* id;     // keybinds.ini key
    const char* label;  // button name shown in the menu
    std::string key;    // SDL key name
};
inline constexpr int kButtonCount = 10;
void default_keys(KeyBinding (&keys)[kButtonCount]);  // A = Z, B = X, the arrows move
void load_keys(const std::filesystem::path& dir, KeyBinding (&keys)[kButtonCount]);
void save_keys(const std::filesystem::path& dir, const KeyBinding (&keys)[kButtonCount]);

// Gamepad buttons of the GBA buttons a player may move, kept in input.ini (the file the game reads
// its gamepad binds from) as SDL gamepad sources ("a", "leftshoulder", "lefttrigger+", ...). The
// d-pad and the left stick always move. Both Options > Controls and the game menu change them.
struct PadButton {
    const char* id;      // input.ini key
    const char* label;   // GBA button
    const char* source;  // default SDL gamepad source
};
inline constexpr PadButton kPadButtons[] = {
    {"a", "A", "a"},
    {"b", "B", "b"},
    {"l", "L", "leftshoulder"},
    {"r", "R", "rightshoulder"},
    {"start", "Start", "start"},
    {"select", "Select", "back"},
};
inline constexpr int kPadButtonCount = static_cast<int>(sizeof(kPadButtons) / sizeof(kPadButtons[0]));
// The gamepad source of button `b`: a [mapping.<guid>] section (one gamepad's own binds) wins over
// [mapping]; the default when input.ini has neither.
std::string load_pad_button(const std::filesystem::path& dir, int b);
// Writes `source` for button `b` in [mapping] and in every [mapping.<guid>] that has the button.
void save_pad_button(const std::filesystem::path& dir, int b, const std::string& source);

// The newest saved online match in <dir>/netplay, or empty.
std::filesystem::path newest_online_save(const std::filesystem::path& dir);

// Options > Online, once every player has agreed an online save: writes this player's own console
// save from it (`agreed`) to their single-player save file, if that file still holds the save
// the match started from (`started`), or if there is no file and a new match (not `resumed`)
// started from a blank cartridge. The old file is kept as <save>.before-online.bak, one backup
// that each copy replaces. Both writes are atomic; a failure leaves the save file as it was.
// Unchanged: nothing new was saved online, so nothing is written. `detail` says why for Kept
// (the file is left alone) and Failed (an empty `agreed` means it could not be decoded).
enum class OnlineCopy { Unchanged, Copied, Kept, Failed };
const char* online_copy_name(OnlineCopy result);  // "unchanged", "copied", "kept", "failed"
OnlineCopy copy_online_save(const std::filesystem::path& save, const std::vector<std::uint8_t>& started,
                            const std::vector<std::uint8_t>& agreed, bool resumed, std::string& detail);

}  // namespace kamo
