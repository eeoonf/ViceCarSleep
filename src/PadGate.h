#pragma once

#include <cstdint>

namespace carsleep {

// The D-Pad as the game itself receives it. Some runners feed the engine's pad object directly, past XInput, so
// ViceHook neither reports the D-Pad to key handlers nor keeps it from the game. While held (a lease the dialog renews
// every frame), D-Pad presses are kept from the game and handed to the dialog.
// Game build 1.0.2.1 only: on anything else Install() returns false and the ViceHook path is used alone.
class PadGate {
public:
    static bool Install(void* gameBase);
    static void Uninstall();

    static void Hold(uint64_t untilMs);
    static bool TakeUp();
    static bool TakeDown();
    // A button was pressed since the last call.
    static bool TakeAnyPress();
    static void Forget();
};

}  // namespace carsleep
