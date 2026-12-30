#include "PadGate.h"
#include "Logger.h"

#include <windows.h>
#include <MinHook.h>

#include <atomic>
#include <cstring>

namespace carsleep {
namespace {

using SetButtonFn = void (*)(void* pad, uint32_t button, uint32_t down);

constexpr uintptr_t kSetButtonRva = 0x439EEB0;
constexpr uint32_t kDpadUp = 0xC;
constexpr uint32_t kDpadDown = 0xE;
constexpr uint32_t kDpadLeft = 0xF;  // 0xC up, 0xD right, 0xE down, 0xF left

SetButtonFn g_original = nullptr;
void* g_target = nullptr;
bool g_tried = false;
std::atomic<uint64_t> g_holdUntilMs{0};
std::atomic<bool> g_up{false};
std::atomic<bool> g_down{false};
std::atomic<bool> g_any{false};
bool g_was[32]{};      // Only touched by the thread that feeds the pad.
bool g_kept[32]{};     // Pressed while held: kept from the game until released, even after the dialog closes.

void OnSetButton(void* pad, uint32_t button, uint32_t down) {
    if (button < 32) {
        const bool now = down != 0;
        const bool pressed = now && !g_was[button];
        g_was[button] = now;
        if (pressed) g_any.store(true, std::memory_order_release);

        if (button >= kDpadUp && button <= kDpadLeft) {
            const bool held = GetTickCount64() < g_holdUntilMs.load(std::memory_order_acquire);
            if (!now) {
                g_kept[button] = false;
            } else if (held) {
                g_kept[button] = true;
                if (pressed && button == kDpadUp) g_up.store(true, std::memory_order_release);
                if (pressed && button == kDpadDown) g_down.store(true, std::memory_order_release);
            }
            if (g_kept[button]) down = 0;
        }
    }
    g_original(pad, button, down);
}

}  // namespace

bool PadGate::Install(void* gameBase) {
    if (g_target) return true;
    if (g_tried || !gameBase) return false;
    g_tried = true;

    auto* at = static_cast<uint8_t*>(gameBase) + kSetButtonRva;
    // mov eax,1; shlx eax,eax,edx. Another mod's hook may already have replaced the first five bytes with a jump.
    static const uint8_t kHead[5] = {0xB8, 0x01, 0x00, 0x00, 0x00};
    static const uint8_t kTail[5] = {0xC4, 0xE2, 0x69, 0xF7, 0xC0};
    uint8_t found[10]{};
    SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), at, found, sizeof(found), &got) || got != sizeof(found) ||
        std::memcmp(found + 5, kTail, sizeof(kTail)) != 0 ||
        (std::memcmp(found, kHead, sizeof(kHead)) != 0 && found[0] != 0xE9)) {
        Logger::Instance().Info("Pad gate: the game's pad function is not where build 1.0.2.1 has it; using ViceHook input only.");
        return false;
    }

    MH_STATUS status = MH_Initialize();
    if (status == MH_ERROR_ALREADY_INITIALIZED) status = MH_OK;
    if (status == MH_OK) status = MH_CreateHook(at, reinterpret_cast<void*>(&OnSetButton), reinterpret_cast<void**>(&g_original));
    if (status == MH_OK) status = MH_EnableHook(at);
    if (status != MH_OK) {
        Logger::Instance().Warn("Pad gate: hook failed (%d); using ViceHook input only.", static_cast<int>(status));
        return false;
    }
    g_target = at;
    Logger::Instance().Info("Pad gate installed%s: D-Pad is read from the game's own pad.",
                            found[0] == 0xE9 ? " (over another mod's hook)" : "");
    return true;
}

void PadGate::Uninstall() {
    if (!g_target) return;
    MH_DisableHook(g_target);
    Sleep(50);  // Let a call already inside OnSetButton finish before the module can go.
    MH_RemoveHook(g_target);
    MH_Uninitialize();
    g_target = nullptr;
}

void PadGate::Hold(uint64_t untilMs) { g_holdUntilMs.store(untilMs, std::memory_order_release); }
bool PadGate::TakeUp() { return g_up.exchange(false, std::memory_order_acq_rel); }
bool PadGate::TakeDown() { return g_down.exchange(false, std::memory_order_acq_rel); }
bool PadGate::TakeAnyPress() { return g_any.exchange(false, std::memory_order_acq_rel); }
void PadGate::Forget() {
    g_up.store(false, std::memory_order_release);
    g_down.store(false, std::memory_order_release);
}

}  // namespace carsleep
