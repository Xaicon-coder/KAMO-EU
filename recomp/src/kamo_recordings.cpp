#include "kamo_recordings.h"

#include <chrono>
#include <string>
#include <system_error>
#include <vector>

namespace kamo {

int remove_old_recordings(const std::filesystem::path& dir) {
    const auto limit = std::filesystem::file_time_type::clock::now() - std::chrono::hours(24 * kRecordingDays);
    std::vector<std::filesystem::path> old;
    std::error_code ec;
    std::filesystem::directory_iterator it(dir / "diagnostics" / "replays", ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        // KAMO-<date>-<time>-<process>-<part>.replay, and the files that go with it (.replay.state...).
        const auto name = it->path().filename().u8string();
        if (name.rfind(u8"KAMO-", 0) != 0 || name.find(u8".replay") == std::u8string::npos) continue;
        std::error_code file_ec;
        if (!it->is_regular_file(file_ec) || file_ec) continue;
        const auto written = it->last_write_time(file_ec);
        if (!file_ec && written < limit) old.push_back(it->path());
    }
    int removed = 0;
    for (const auto& path : old) {
        std::error_code file_ec;
        if (std::filesystem::remove(path, file_ec)) ++removed;
    }
    return removed;
}

}  // namespace kamo
