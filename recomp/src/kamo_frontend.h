#pragma once
// KAMO's own menu window, shown when KAMO.exe starts: first-run ROM setup, then
// Play alone / Play online / Options, plus automatic updates.

#include <filesystem>
#include <string>
#include <vector>

#include "kamo_language.h"
#include "runtime.h"

namespace kamo {

// Runs the menu. Returns true to start the game: `args` then carries the ROM and the player's
// settings, and for an online match `options.netplay` holds the room's launch. False quits.
// `dir` holds the player's files (settings, saves), `app_dir` KAMO's own (assets, libraries).
bool run_frontend(std::vector<std::string>& args, gbarecomp::RunOptions& options,
                  const std::filesystem::path& dir, const std::filesystem::path& app_dir,
                  bool play_now);  // --play: start the game without showing the menu (when the ROM is set)

// Leaves the online room and closes the lobby connection opened by the menu, if any. Called
// when an online match ends: the room must not stay listed while KAMO keeps running.
void close_online(int result);

// The language of KAMO's texts: the one chosen in Options (kamo.ini in `dir`) or the system's.
// KAMO_LANG (en, es, it, fr or de) overrides both.
Language use_language(const std::filesystem::path& dir);

}  // namespace kamo
