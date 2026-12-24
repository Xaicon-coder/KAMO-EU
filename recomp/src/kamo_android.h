#pragma once
// What the updater asks of Android (kamo_update.h), through the app's Java class
// com.xaicon.kamoeu.KamoAndroid: HTTPS, a file's SHA-256 and the installation of an APK. Usable from
// any thread of the app; never in the performance test's own program, which has no Java.

#include <atomic>
#include <filesystem>
#include <fstream>
#include <string>

namespace kamo::android {

// HTTPS GET. Writes the body to `out` (string) or `file`; follows redirects.
bool http_get(const std::string& url, std::string* out, std::ofstream* file, std::atomic<int>* progress,
              std::string* error);

// SHA-256 of a file as lowercase hex, or "" when it cannot be read.
std::string sha256_file(const std::filesystem::path& path);

// The network in use is paid by the megabyte (or Android does not say).
bool metered_network();

// Hands an APK to Android's package installer, which asks the player and then replaces this app.
// What came of it is install_state(), Waiting from reset_install() until there is an answer.
enum class Install { Waiting, Declined, Failed };
void reset_install();
void install_package(const std::filesystem::path& apk);
Install install_state(std::string* error);
void abandon_install();

void open_url(const char* url);

}  // namespace kamo::android
