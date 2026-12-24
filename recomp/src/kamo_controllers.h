#pragma once
// Keeps a USB or Bluetooth device that does not answer from delaying KAMO's windows (Windows).
//
// Looking for controllers, DirectInput asks every input device for its name, and SDL does the same
// with keyboards and mice. A device can stop answering that question while it still works, as a
// mouse and a keyboard did after the PC slept: Windows then waits 5 seconds each time, which
// added up to 30-55 seconds before the menu and again before the game.

namespace kamo {

// Runs DirectInput's search on a thread of its own. If it is not done within a second, this KAMO,
// and the ones it starts, leave out both questions. SDL's other drivers (XInput, HIDAPI and
// Windows.Gaming.Input) still find controllers, also ones connected later. Call once, before
// SDL starts. The player's own SDL_DIRECTINPUT_ENABLED wins. Does nothing on other systems.
void check_controller_search();

// Leaves both questions out of an online match, whatever the search did when KAMO started: SDL asks
// again whenever a device is connected or removed, on the thread that runs the match, and the other
// players drop one that is silent for 20 seconds. Call once the match is chosen, before its window.
void prepare_online_controllers();

}  // namespace kamo
