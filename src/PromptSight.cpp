#include "PromptSight.h"
#include "Logger.h"

#include <windows.h>

#include <cstring>

namespace carsleep {
namespace {

// Build 1.0.2.1. HUD::_UI_PROMPT_IS_VALID does the same: takes the lock, looks the prompt up, gives the lock back.
constexpr uintptr_t kIsValidNative = 0x450B100;
constexpr uintptr_t kIsValidBody = 0x450C920;
constexpr uintptr_t kLookup = 0x29E8D30;
constexpr uintptr_t kLock = 0x4B40;
constexpr uintptr_t kUnlock = 0x4D9DAB0;
constexpr uintptr_t kPromptLock = 0xAAD44E0;
constexpr std::size_t kHiddenBecause = 0xBD8;  // 0 while the prompt is drawn

using LookupFn = uint8_t* (*)(int);
using LockFn = void (*)(void*);

uint8_t* g_base = nullptr;
bool g_tried = false;

bool Has(uint8_t* base, uintptr_t rva, const uint8_t* bytes, std::size_t count) {
    uint8_t found[64]{};
    SIZE_T got = 0;
    return count <= sizeof(found) && ReadProcessMemory(GetCurrentProcess(), base + rva, found, count, &got) &&
           got == count && std::memcmp(found, bytes, count) == 0;
}

template <typename T>
bool Read(uintptr_t at, T& out) {
    SIZE_T got = 0;
    return at > 0xFFFF && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(at), &out, sizeof(out), &got) &&
           got == sizeof(out);
}

}  // namespace

void PromptSight::Init(void* gameBase) {
    if (g_tried || !gameBase) return;
    g_tried = true;
    // The whole native: the calls and the lock's address are in it, so these are the functions it uses itself. The lock
    // functions are not compared, as Anachronic leads them to its own.
    static const uint8_t isValid[] = {
        0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x31, 0x48,
        0x8D, 0x3D, 0xCA, 0x93, 0x5C, 0x06, 0x48, 0x89, 0xF9, 0xE8, 0x22, 0x9A, 0xAF, 0xFB, 0x48, 0x8B,
        0x06, 0x8B, 0x08, 0xE8, 0xF8, 0x17, 0x00, 0x00, 0x48, 0x8B, 0x4E, 0x08, 0x0F, 0xB6, 0xC0, 0x48,
        0x89, 0x01, 0x48, 0x89, 0xF9, 0x48, 0x83, 0xC4, 0x28, 0x5F, 0x5E, 0xE9, 0x70, 0x29, 0x89, 0x00};
    static const uint8_t body[] = {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x07, 0xC4, 0x4D, 0xFE, 0x48, 0x85, 0xC0};
    static const uint8_t lookup[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8};
    auto* const base = static_cast<uint8_t*>(gameBase);
    const bool nativeOk = Has(base, kIsValidNative, isValid, sizeof(isValid));
    const bool bodyOk = Has(base, kIsValidBody, body, sizeof(body));
    const bool lookupOk = Has(base, kLookup, lookup, sizeof(lookup));
    if (nativeOk && bodyOk && lookupOk) {
        g_base = base;
        Logger::Instance().Info("Prompt check ready: rows that the game hides are drawn by the mod.");
    } else {
        Logger::Instance().Warn("Prompt check off: not the prompt functions of build 1.0.2.1 (native=%d, body=%d, lookup=%d).",
                                nativeOk ? 1 : 0, bodyOk ? 1 : 0, lookupOk ? 1 : 0);
    }
}

int PromptSight::Look(int handle) {
    if (!g_base || handle == 0) return kUnknown;
    const auto base = reinterpret_cast<uintptr_t>(g_base);
    void* const lock = g_base + kPromptLock;
    int because = kUnknown;
    reinterpret_cast<LockFn>(base + kLock)(lock);
    if (const uint8_t* const prompt = reinterpret_cast<LookupFn>(base + kLookup)(handle)) {
        because = *reinterpret_cast<const volatile int*>(prompt + kHiddenBecause);
    }
    reinterpret_cast<LockFn>(base + kUnlock)(lock);
    return because < 0 ? kUnknown : because;
}

void PromptSight::LogDrawn() {
    if (!g_base) return;
    // The game's list of prompts in use: rows with a hash at +0x24 and, if a prompt stands behind it, that at +0x1F0.
    constexpr uintptr_t kManager = 0xA9B3E18;
    uintptr_t manager = 0, rows = 0;
    uint32_t count = 0;
    if (!Read(reinterpret_cast<uintptr_t>(g_base) + kManager, manager) || !Read(manager + 0xBF4, count) ||
        !Read(manager + 0xBF8, rows) || count > 64) {
        return;
    }
    for (uint32_t i = 0; i < count; ++i) {
        uintptr_t row = 0, prompt = 0, text = 0;
        uint32_t hash = 0, because = 0, priority = 0;
        uint8_t kind = 0;
        uint16_t action = 0;
        if (!Read(rows + i * 8u, row) || !Read(row + 0x24, hash) || !Read(row + 0xDC, kind)) continue;
        if ((kind & 0x10u) != 0 && Read(row + 0x1F0, prompt) && prompt != 0) {
            (void)Read(prompt + kHiddenBecause, because);
            (void)Read(prompt + 0xB8, priority);
            (void)Read(prompt + 0x30, action);
            (void)Read(prompt + 0xB50, text);
        }
        char label[49]{};
        for (int c = 0; text != 0 && c < 48 && Read(text + c, label[c]) && label[c] != 0; ++c) {
        }
        Logger::Instance().Info("  in use: row 0x%08X, input 0x%04X, priority %u, hidden 0x%X, '%s'", hash, action, priority,
                                because, label);
    }
}

}  // namespace carsleep
