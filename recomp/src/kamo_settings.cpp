#include "kamo_settings.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <system_error>
#include <vector>

#include <recomp_persistence/atomic_file.h>

#include "kamo_game.h"
#include "kamo_gpu.h"
#include "kamo_graphics.h"
#include "kamo_language.h"
#include "sha1.h"

namespace kamo {
namespace {

std::string trim(std::string s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
}

// At most `max` bytes of a UTF-8 text, never half a character.
std::string clip(const std::string& s, std::size_t max) {
    if (s.size() <= max) return s;
    while (max > 0 && (static_cast<unsigned char>(s[max]) & 0xC0) == 0x80) --max;
    return s.substr(0, max);
}

int to_int(const std::string& s, int fallback) {
    try { return std::stoi(s); } catch (...) { return fallback; }
}

// All the bytes of a file; false if it cannot be read.
bool read_bytes(const std::filesystem::path& path, std::vector<std::uint8_t>& bytes) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return !in.bad();
}

// Replaces (or creates) a file atomically: on failure the previous file is still there.
bool store_bytes(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    return recomp_atomic_file_store(utf8(path).c_str(), bytes.data(), bytes.size()) != 0;
}

// The same for a settings file: KAMO closing, or a full disk, halfway through leaves the old one.
void store_text(const std::filesystem::path& path, const std::string& text) {
    std::string out;
#if defined(_WIN32)
    for (const char c : text) {  // the line ends Windows' own text files have
        if (c == '\n') out += '\r';
        out += c;
    }
#else
    out = text;
#endif
    if (!recomp_atomic_file_store(utf8(path).c_str(), out.data(), out.size()))
        std::fprintf(stderr, "KAMO: cannot write %s\n", utf8(path).c_str());
}

void store_lines(const std::filesystem::path& path, const std::vector<std::string>& lines) {
    std::string text;
    for (const auto& line : lines) text += line + "\n";
    store_text(path, text);
}

}  // namespace

Settings load_settings(const std::filesystem::path& dir) {
    Settings s;
    // RecompLauncher may have made a kamo.ini with a few keys; only KAMO writes `filter`.
    std::error_code ec;
    s.first_run = !std::filesystem::exists(dir / "saves", ec);
    std::ifstream in(dir / "kamo.ini");
    std::string line;
    while (std::getline(in, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const auto key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        if (key == "name") s.name = clip(value, 24);
        else if (key == "language") { Language known; s.language = language_from_code(value, known) ? value : "auto"; }
        else if (key == "scale") s.scale = std::clamp(to_int(value, 3), 1, 6);
        else if (key == "fullscreen") s.fullscreen = std::clamp(to_int(value, 0), 0, 2);
        else if (key == "show_fps") s.show_fps = value == "1";
        else if (key == "enhanced_audio") s.enhanced_audio = value == "1";
        else if (key == "colors") s.colors = std::clamp(to_int(value, 0), 0, 3);
        else if (key == "scanlines") s.scanlines = std::clamp(to_int(value, 0), 0, 3);
        else if (key == "stretch") s.stretch = value == "1";
        else if (key == "widescreen_beta") s.widescreen = value == "1";
        else if (key == "widescreen_distance") s.widescreen_distance = std::clamp(to_int(value, 0), 0, 3);
        else if (key == "volume") s.volume = std::clamp(to_int(value, 10), 0, 100);
        else if (key == "filter") { s.filter = value; s.first_run = false; }  // the menu checks it (kImageFilters)
        else if (key == "half_rate") s.half_rate = value == "1";
        else if (key == "graphics") s.graphics = value;
        else if (key == "measured_graphics") s.measured_graphics = graphics_level(value) ? value : "";
        else if (key == "ask_updates") s.ask_updates = value == "1";
        else if (key == "record_games") s.record_games = value == "1";
        else if (key == "gpu") s.gpu = gpu_choice(value);
        else if (key == "input_delay") s.input_delay = std::clamp(to_int(value, 0), 0, 10);
        else if (key == "kirby_color") s.kirby_color = value.size() == 6 ? value : "";
        else if (key == "show_names_beta") s.show_names = value == "1";
        else if (key == "online_to_single_save") s.copy_online_progress = value == "1";
        else if (key == "lan") s.lan = value == "1";
        else if (key == "lan_host") s.lan_host = value.substr(0, 63);
    }
    // The menu offers one picture choice: older files could have both on, and widescreen wins.
    if (s.widescreen) s.stretch = false;
    // RecompLauncher's settings page writes only `graphics`: there the level wins over the filter
    // and frames left in the file.
    const char* launcher = std::getenv("RECOMPLAUNCHER");
    if (launcher && launcher[0] == '1') apply_graphics(s, true);
    else check_graphics(s);
    return s;
}

void save_settings(const std::filesystem::path& dir, const Settings& s) {
    std::ostringstream out;
    out << "[kamo]\n"
        << "name = " << s.name << "\n"
        << "language = " << s.language << "\n"
        << "scale = " << s.scale << "\n"
        << "fullscreen = " << s.fullscreen << "\n"
        << "show_fps = " << (s.show_fps ? 1 : 0) << "\n"
        << "enhanced_audio = " << (s.enhanced_audio ? 1 : 0) << "\n"
        << "colors = " << s.colors << "\n"
        << "scanlines = " << s.scanlines << "\n"
        << "stretch = " << (s.stretch ? 1 : 0) << "\n"
        << "widescreen_beta = " << (s.widescreen ? 1 : 0) << "\n"
        << "widescreen_distance = " << s.widescreen_distance << "\n"
        << "volume = " << s.volume << "\n"
        << "filter = " << s.filter << "\n"
        << "half_rate = " << (s.half_rate ? 1 : 0) << "\n"
        << "graphics = " << s.graphics << "\n"
        << "measured_graphics = " << s.measured_graphics << "\n"
        << "ask_updates = " << (s.ask_updates ? 1 : 0) << "\n"
        << "record_games = " << (s.record_games ? 1 : 0) << "\n"
        << "gpu = " << s.gpu << "\n"
        << "input_delay = " << s.input_delay << "\n"
        << "kirby_color = " << s.kirby_color << "\n"
        << "show_names_beta = " << (s.show_names ? 1 : 0) << "\n"
        << "online_to_single_save = " << (s.copy_online_progress ? 1 : 0) << "\n"
        << "lan = " << (s.lan ? 1 : 0) << "\n"
        << "lan_host = " << s.lan_host << "\n";
    store_text(dir / "kamo.ini", out.str());
}

std::filesystem::path load_rom_path(const std::filesystem::path& dir) {
    std::ifstream in(dir / "rom.cfg");
    std::string line;
    std::getline(in, line);
    if (line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3);  // the installer writes a BOM
    line = trim(line);
    return line.empty() ? std::filesystem::path{} : std::filesystem::u8path(line);
}

void save_rom_path(const std::filesystem::path& dir, const std::filesystem::path& rom) {
    store_text(dir / "rom.cfg", utf8(rom) + "\n");
}

std::string check_rom(const std::filesystem::path& rom) {
    std::error_code ec;
    if (rom.empty() || !std::filesystem::is_regular_file(rom, ec)) return "not-found";
    const auto size = std::filesystem::file_size(rom, ec);
    if (ec || size == 0 || size > 32u * 1024 * 1024) return "wrong-rom";
    std::ifstream in(rom, std::ios::binary);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if (!in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size)))
        return "not-found";
    return gba::sha1(bytes.data(), bytes.size()).hex() == kRomSha1 ? std::string{} : "wrong-rom";
}

void default_keys(KeyBinding (&keys)[kButtonCount]) {
    static const KeyBinding defaults[kButtonCount] = {
        {"a", "A", "Z"},           {"b", "B", "X"},
        {"l", "L", "C"},           {"r", "R", "V"},
        {"start", "Start", "Return"}, {"select", "Select", "Right Shift"},
        {"up", "Up", "Up"},        {"down", "Down", "Down"},
        {"left", "Left", "Left"},  {"right", "Right", "Right"},
    };
    std::copy(std::begin(defaults), std::end(defaults), std::begin(keys));
}

void load_keys(const std::filesystem::path& dir, KeyBinding (&keys)[kButtonCount]) {
    default_keys(keys);
    std::ifstream in(dir / "keybinds.ini");
    std::string line;
    bool player1 = false;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        if (line[0] == '[') { player1 = line == "[player1]"; continue; }
        const auto eq = line.find('=');
        if (!player1 || eq == std::string::npos) continue;
        const auto key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        for (auto& k : keys)
            if (key == k.id && !value.empty()) k.key = value;
    }
}

void save_keys(const std::filesystem::path& dir, const KeyBinding (&keys)[kButtonCount]) {
    // Rewrite only the [player1] lines this menu owns; keep everything else.
    std::vector<std::string> lines;
    {
        std::ifstream in(dir / "keybinds.ini");
        std::string line;
        while (std::getline(in, line)) lines.push_back(line);
    }
    bool written[kButtonCount] = {};
    bool player1 = false;
    std::size_t player1_end = lines.size();
    bool has_player1 = false;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const auto t = trim(lines[i]);
        if (!t.empty() && t[0] == '[') {
            if (player1) player1_end = i;
            player1 = t == "[player1]";
            has_player1 |= player1;
            continue;
        }
        const auto eq = t.find('=');
        if (!player1 || t.empty() || t[0] == '#' || eq == std::string::npos) continue;
        const auto key = trim(t.substr(0, eq));
        for (int k = 0; k < kButtonCount; ++k)
            if (key == keys[k].id) { lines[i] = key + " = " + keys[k].key; written[k] = true; }
    }
    if (!has_player1) { lines.push_back("[player1]"); player1_end = lines.size(); }
    std::vector<std::string> missing;
    for (int k = 0; k < kButtonCount; ++k)
        if (!written[k]) missing.push_back(std::string(keys[k].id) + " = " + keys[k].key);
    lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(player1_end), missing.begin(), missing.end());
    store_lines(dir / "keybinds.ini", lines);
}

std::string load_pad_button(const std::filesystem::path& dir, int b) {
    if (b < 0 || b >= kPadButtonCount) return {};
    std::ifstream in(dir / "input.ini");
    std::string line, section, global, own;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        if (line[0] == '[') { section = line; continue; }
        const auto eq = line.find('=');
        if (eq == std::string::npos || trim(line.substr(0, eq)) != kPadButtons[b].id) continue;
        auto value = trim(line.substr(eq + 1));
        std::transform(value.begin(), value.end(), value.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (section == "[mapping]") global = value;
        else if (section.rfind("[mapping.", 0) == 0 && own.empty()) own = value;
    }
    if (!own.empty()) return own;
    return global.empty() ? std::string(kPadButtons[b].source) : global;
}

void save_pad_button(const std::filesystem::path& dir, int b, const std::string& source) {
    if (b < 0 || b >= kPadButtonCount) return;
    std::vector<std::string> lines;
    {
        std::ifstream in(dir / "input.ini");
        std::string line;
        while (std::getline(in, line)) lines.push_back(line);
    }
    const std::string id = kPadButtons[b].id;
    std::string column = id;
    column.resize(std::max<std::size_t>(column.size() + 1, 12), ' ');  // input.ini's key column
    std::string section;
    bool has_mapping = false, in_mapping = false, written_global = false;
    std::size_t mapping_end = lines.size();
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const auto t = trim(lines[i]);
        if (!t.empty() && t[0] == '[') {
            if (in_mapping) mapping_end = i;
            section = t;
            in_mapping = t == "[mapping]";
            has_mapping |= in_mapping;
            continue;
        }
        const auto eq = t.find('=');
        if (eq == std::string::npos || trim(t.substr(0, eq)) != id) continue;
        if (section == "[mapping]" || section.rfind("[mapping.", 0) == 0) {
            lines[i] = column + "= " + source;
            written_global |= section == "[mapping]";
        }
    }
    if (!written_global) {
        if (!has_mapping) { lines.push_back("[mapping]"); mapping_end = lines.size(); }
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(mapping_end), column + "= " + source);
    }
    store_lines(dir / "input.ini", lines);
}

std::filesystem::path newest_online_save(const std::filesystem::path& dir) {
    std::filesystem::path newest;
    std::filesystem::file_time_type newest_time{};
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir / "netplay", ec)) {
        if (!entry.is_regular_file(ec) || entry.path().extension() != ".paired") continue;
        const auto time = entry.last_write_time(ec);
        if (!ec && (newest.empty() || time > newest_time)) {
            newest = entry.path();
            newest_time = time;
        }
    }
    return newest;
}

const char* online_copy_name(OnlineCopy result) {
    switch (result) {
    case OnlineCopy::Unchanged: return "unchanged";
    case OnlineCopy::Copied: return "copied";
    case OnlineCopy::Kept: return "kept";
    case OnlineCopy::Failed: return "failed";
    }
    return "?";
}

OnlineCopy copy_online_save(const std::filesystem::path& save, const std::vector<std::uint8_t>& started,
                            const std::vector<std::uint8_t>& agreed, bool resumed, std::string& detail) {
    if (agreed.empty()) { detail = "the agreed save could not be decoded"; return OnlineCopy::Failed; }
    if (save.empty()) { detail = "no save file path"; return OnlineCopy::Failed; }
    if (agreed == started) return OnlineCopy::Unchanged;
    std::error_code ec;
    const bool exists = std::filesystem::exists(save, ec);
    if (ec) { detail = "cannot check the save file: " + ec.message(); return OnlineCopy::Failed; }
    if (exists) {
        // A file of another size cannot hold the start bytes: skip reading it.
        const auto size = std::filesystem::file_size(save, ec);
        if (!ec && size != started.size()) { detail = "it is not the save that match continued"; return OnlineCopy::Kept; }
        std::vector<std::uint8_t> bytes;
        if (!read_bytes(save, bytes)) { detail = "cannot read the save file"; return OnlineCopy::Failed; }
        if (bytes != started) { detail = "it is not the save that match continued"; return OnlineCopy::Kept; }
        auto backup = save;
        backup += ".before-online.bak";
        if (!store_bytes(backup, bytes)) { detail = "cannot write " + utf8(backup.filename()); return OnlineCopy::Failed; }
    } else if (resumed || !std::all_of(started.begin(), started.end(), [](std::uint8_t b) { return b == 0xFF; })) {
        // Without a file, only a new match's blank cartridge is surely this player's own.
        detail = resumed ? "there is no save file and that match was resumed"
                         : "there is no save file and that match did not start from a blank cartridge";
        return OnlineCopy::Kept;
    }
    if (!store_bytes(save, agreed)) { detail = "cannot write the save file"; return OnlineCopy::Failed; }
    return OnlineCopy::Copied;
}

}  // namespace kamo
