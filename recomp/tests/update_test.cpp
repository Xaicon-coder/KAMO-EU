// Checks what KAMO reads from a GitHub release. Needs no ROM, no window and no network:
//   g++ -std=c++20 -Irecomp/src recomp/tests/update_test.cpp recomp/src/kamo_update.cpp -pthread -o update_test
#include <cstdio>
#include <string>

#include "kamo_update.h"

using namespace kamo;

static int failures = 0;

static void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::fprintf(stderr, "FAILED: %s\n", what);
}

static std::string asset(const std::string& name, int size, const std::string& digest,
                         const std::string& owner = "Xaicon-coder") {
    return R"({"name":")" + name + R"(","size":)" + std::to_string(size) + R"(,"digest":)" +
           (digest.empty() ? "null" : "\"sha256:" + digest + "\"") +
           R"(,"browser_download_url":"https://github.com/)" + owner + "/KAMO-EU/releases/download/v1.2.0/" + name + "\"}";
}

static std::string release(const std::string& assets) {
    return R"({"tag_name":"v1.2.0","assets":[)" + assets + "]}";
}

int main() {
    const std::string windows = asset("KAMO-EU-1.2.0-Windows-x64.zip", 70, "AA11") + "," +
                                asset("KAMO-EU-Setup-1.2.0.exe", 46, "bb22");
    const std::string all = release(asset("KAMO-EU-1.2.0-Android.apk", 47, "CC33") + "," + windows + "," +
                                    asset("SHA256SUMS.txt", 1, "dd44"));

    const auto pc = parse_release(all, false);
    check(pc.version == "1.2.0", "the version without its v");
    check(pc.installer_url.ends_with("/KAMO-EU-Setup-1.2.0.exe") && pc.size == 46 && pc.sha256 == "bb22",
          "Windows: the installer");
    check(pc.zip_url.ends_with("-Windows-x64.zip") && pc.zip_size == 70 && pc.zip_sha256 == "aa11",
          "Windows: the zip, its digest in lowercase");

    const auto phone = parse_release(all, true);
    check(phone.installer_url.ends_with("/KAMO-EU-1.2.0-Android.apk") && phone.size == 47 && phone.sha256 == "cc33",
          "Android: the APK");
    check(parse_release(release(windows), true).installer_url.empty(), "Android: a release for Windows only");
    check(parse_release(release(asset("KAMO-EU-1.2.0-release.apk", 47, "cc33")), true).installer_url.empty(),
          "Android: an APK named otherwise is not an update");
    check(parse_release(release(asset("KAMO-EU-1.2.0-Android.apk", 47, "cc33", "someone")), true).installer_url.empty(),
          "a file from another repository is not an update");
    check(parse_release(release(asset("KAMO-EU-1.2.0-Android.apk", 47, "")), true).sha256.empty(), "no digest");
    check(parse_release("{}", true).version.empty(), "an answer that is no release");

    check(version_newer("1.0.10", "1.0.9"), "1.0.10 is newer than 1.0.9");
    check(!version_newer("1.0.1", "1.0.1"), "the same version is not newer");
    check(!version_newer("1.0.0", "1.0.1"), "an older version is not newer");
    if (failures == 0) std::puts("releases: ok");
    return failures ? 1 : 0;
}
