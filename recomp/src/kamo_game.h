#pragma once
// Game identity and netplay capabilities shared by the KAMO executable and its test tools.

#include <memory>

#include "multiplayer_launch.h"

namespace kamo {

inline constexpr const char* kGameName = "Kirby & The Amazing Mirror";
inline constexpr const char* kProgramId = "kamo-b8kp";
// Supported dump: Kirby & The Amazing Mirror (Europe, En,Fr,De,Es,It), game code B8KP.
inline constexpr const char* kRomSha1 = "6f478a455383a2a12378f292581dfd7300300700";
inline constexpr const char* kRomSha256 = "7cfaae602e91ded22b11d573cfa5051944aab4df8caf0888db3d9a102deb4ce4";

// Netplay description of this build: identity, up to four consoles on one cable.
std::shared_ptr<gbarecomp::GbaNetplayLaunch> make_netplay_launch();

}  // namespace kamo
