#include "kamo_gpu.h"

#include <cstdio>
#include <cstdlib>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dxgi.h>
#endif

namespace kamo {

std::string gpu_choice(const std::string& saved) {
    return saved == "integrated" || saved == "software" ? saved : "auto";
}

#if defined(_WIN32)
namespace {

// Windows' per-application graphics preference (Settings > Display > Graphics): a value named
// after the executable's full path. 1 = power saving, 2 = high performance.
constexpr const wchar_t* kPreferenceKey = L"Software\\Microsoft\\DirectX\\UserGpuPreferences";
constexpr const wchar_t* kPowerSaving = L"GpuPreference=1;";

std::wstring executable() {
    wchar_t path[32768];
    const DWORD n = GetModuleFileNameW(nullptr, path, DWORD(sizeof(path) / sizeof(path[0])));
    return n ? std::wstring(path, n) : std::wstring();
}

void set_power_saving(bool on) {
    const std::wstring exe = executable();
    if (exe.empty()) return;
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kPreferenceKey, 0, nullptr, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, nullptr,
                        &key, nullptr) != ERROR_SUCCESS)
        return;
    if (on) {
        RegSetValueExW(key, exe.c_str(), 0, REG_SZ, reinterpret_cast<const BYTE*>(kPowerSaving),
                       DWORD((wcslen(kPowerSaving) + 1) * sizeof(wchar_t)));
    } else {
        // Withdraw only what KAMO writes; "high performance" set in Windows Settings stays.
        wchar_t value[64] = {};
        DWORD size = sizeof(value) - sizeof(wchar_t), type = 0;
        if (RegQueryValueExW(key, exe.c_str(), nullptr, &type, reinterpret_cast<BYTE*>(value), &size) == ERROR_SUCCESS &&
            type == REG_SZ && wcscmp(value, kPowerSaving) == 0)
            RegDeleteValueW(key, exe.c_str());
    }
    RegCloseKey(key);
}

}  // namespace

void apply_gpu_choice(const std::string& saved, bool changed) {
    const std::string choice = gpu_choice(saved);
    // SDL reads SDL_RENDER_DRIVER when the game window makes its renderer.
    if (choice == "software") _putenv_s("SDL_RENDER_DRIVER", "software");
    if (choice == "integrated") set_power_saving(true);
    else if (changed) set_power_saving(false);
}

std::string graphics_adapter_name() {
    std::string name;
    IDXGIFactory1* factory = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))) || !factory) return name;
    IDXGIAdapter1* adapter = nullptr;
    if (SUCCEEDED(factory->EnumAdapters1(0, &adapter)) && adapter) {
        DXGI_ADAPTER_DESC1 desc{};
        if (SUCCEEDED(adapter->GetDesc1(&desc))) {
            char utf8[256] = {};
            if (WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, utf8, sizeof(utf8) - 1, nullptr, nullptr) > 0)
                name = utf8;
        }
        adapter->Release();
    }
    factory->Release();
    return name;
}
#else
void apply_gpu_choice(const std::string& saved, bool) {
    if (gpu_choice(saved) == "software") setenv("SDL_RENDER_DRIVER", "software", 1);
}

std::string graphics_adapter_name() { return {}; }
#endif

}  // namespace kamo
