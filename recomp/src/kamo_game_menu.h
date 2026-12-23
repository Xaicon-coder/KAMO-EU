#pragma once
// The in-game menu (F1, Esc, a stick click): GBARecomp's menu with KAMO's colours, font and
// language, the rows of Options > Display and sound, and a Shortcuts page. Changes made there
// are kept in kamo.ini, so the next game starts with them.

#include <filesystem>

#include "runtime.h"

namespace kamo {

// Call before gbarecomp::run_game. `dir` holds kamo.ini, `app_dir` assets/.
void setup_game_menu(gbarecomp::RunOptions& options, const std::filesystem::path& dir,
                     const std::filesystem::path& app_dir);

}  // namespace kamo
