#include "kamo_controllers.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>

#include <SDL_hints.h>

#include <cstdio>
#include <cstdlib>

namespace kamo {
namespace {

constexpr DWORD kSearchLimitMs = 1000;  // it takes a few milliseconds when every device answers

BOOL CALLBACK next_device(const DIDEVICEINSTANCEW*, void*) { return DIENUM_CONTINUE; }

DWORD WINAPI search(void*) {
    // IID_IDirectInput8W, written out: the DLL is loaded here, so nothing else needs dinput8.
    const GUID iid = {0xBF798031, 0x483A, 0x4DA2, {0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00}};
    using Create = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, void**, IUnknown*);
    const HMODULE library = LoadLibraryExW(L"dinput8.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!library) return 0;
    const auto create = reinterpret_cast<Create>(reinterpret_cast<void*>(GetProcAddress(library, "DirectInput8Create")));
    IDirectInput8W* input = nullptr;
    if (create && SUCCEEDED(create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, iid,
                                   reinterpret_cast<void**>(&input), nullptr))) {
        input->EnumDevices(DI8DEVCLASS_GAMECTRL, next_device, nullptr, DIEDFL_ATTACHEDONLY);
        input->Release();
    }
    return 0;  // the DLL stays loaded: SDL uses it next
}

// For the KAMOs this one starts too, unless it is for the match only.
void use(const char* name, const char* value, bool match_only) {
    SDL_SetHint(name, value);
    if (!match_only) _putenv_s(name, value);
}

void leave_out_directinput(bool match_only) {
    use("SDL_DIRECTINPUT_ENABLED", "0", match_only);
    // Only the names of keyboards and mice, which KAMO does not use; controllers connected
    // later are noticed another way.
    use("SDL_WINDOWS_DETECT_DEVICE_HOTPLUG", "0", match_only);
    // Off in SDL unless asked for: it finds the older gamepads that only DirectInput would.
    if (!std::getenv("SDL_JOYSTICK_WGI")) use("SDL_JOYSTICK_WGI", "1", match_only);
}

}  // namespace

void check_controller_search() {
    if (std::getenv("SDL_DIRECTINPUT_ENABLED")) return;  // set by the player, or by the KAMO that started this one
    const HANDLE thread = CreateThread(nullptr, 0, search, nullptr, 0, nullptr);
    if (!thread) return;
    if (WaitForSingleObject(thread, kSearchLimitMs) == WAIT_TIMEOUT) {
        leave_out_directinput(false);
        std::fprintf(stderr, "KAMO: an input device does not answer; DirectInput is off this time\n");
    }
    CloseHandle(thread);  // a slow search ends by itself
}

void prepare_online_controllers() {
    if (!std::getenv("SDL_DIRECTINPUT_ENABLED")) leave_out_directinput(true);
}

}  // namespace kamo

#else
namespace kamo {
void check_controller_search() {}
void prepare_online_controllers() {}
}  // namespace kamo
#endif
