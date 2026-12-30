#pragma once
// The recordings of single-player games that GBARecomp keeps for bug reports, about 5 MB a minute,
// in <dir>/diagnostics/replays. KAMO records only with Options > Game > Record my games on.

#include <filesystem>

namespace kamo {

inline constexpr int kRecordingDays = 7;

// GBARecomp never deletes the recordings of earlier games: this removes KAMO's own older than
// kRecordingDays and leaves every other file there. Returns how many files it removed.
int remove_old_recordings(const std::filesystem::path& dir);

}  // namespace kamo
