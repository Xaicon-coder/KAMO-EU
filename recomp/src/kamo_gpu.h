#pragma once
// Which graphics device draws KAMO: Options > Display and sound, kamo.ini key `gpu`.
//
// The consoles are drawn by the CPU; the graphics device only scales the finished picture to
// the window. On a PC with two (a laptop's integrated and dedicated GPUs) KAMO.exe asks the
// drivers for the dedicated one (the NvOptimusEnablement / AmdPowerXpressRequestHighPerformance
// exports in main.cpp); the player can choose the other, or none.

#include <string>

namespace kamo {

// "auto": the dedicated GPU when there are two. "integrated": the power-saving one (Windows).
// "software": no GPU, the CPU scales the picture. Anything else reads as "auto".
std::string gpu_choice(const std::string& saved);

// Applies the choice to this process; call before the first window opens. `changed` is true
// when Options just changed it: only then does "auto" withdraw the per-application preference
// KAMO wrote for "integrated" (it may otherwise be the player's own, set in Windows Settings).
// Windows reads that preference once per process, so a change shows the next time KAMO starts.
void apply_gpu_choice(const std::string& choice, bool changed);

// The graphics device Windows hands this process by default, e.g. "NVIDIA GeForce RTX 3060";
// empty when unknown (other systems).
std::string graphics_adapter_name();

}  // namespace kamo
