#include <windows.h>
#include "main.h"

#include "CarSleepMod.h"
#include "Logger.h"

#include <filesystem>
#include <string>

namespace {

using UnloadHandlerRegisterFn = void (*)(HMODULE, void (*)());
using GetLogPathFn = int (*)(char*, int);

HMODULE g_module = nullptr;
carsleep::CarSleepMod g_mod;

std::wstring ResolveLogPath() {
    // 1) Primary: write CarSleep.log right beside ViceHook.log (works across all launchers and hot-reloads).
    if (HMODULE vh = GetModuleHandleW(L"ViceHook.dll")) {
        auto getLog = reinterpret_cast<GetLogPathFn>(GetProcAddress(vh, "getLogPath"));
        if (getLog) {
            char utf8Buf[1024]{};
            const int len = getLog(utf8Buf, static_cast<int>(sizeof(utf8Buf)));
            if (len > 0 && utf8Buf[0] != '\0') {
                const int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8Buf, -1, nullptr, 0);
                if (wlen > 1) {
                    std::wstring wpath(static_cast<size_t>(wlen - 1), L'\0');
                    MultiByteToWideChar(CP_UTF8, 0, utf8Buf, -1, wpath.data(), wlen);
                    std::filesystem::path p(wpath);
                    if (p.has_parent_path()) {
                        return (p.parent_path() / L"CarSleep.log").wstring();
                    }
                }
            }
        }
    }

    // 2) Fallback: write CarSleep.log beside the loaded CarSleep.asi module.
    if (g_module) {
        wchar_t modPath[MAX_PATH]{};
        const DWORD len = GetModuleFileNameW(g_module, modPath, MAX_PATH);
        if (len > 0 && len < MAX_PATH) {
            std::filesystem::path p(modPath);
            if (p.has_parent_path()) {
                return (p.parent_path() / L"CarSleep.log").wstring();
            }
        }
    }

    return L"CarSleep.log";
}

void EnsureLoggerInitialized() {
    carsleep::Logger::Instance().Initialize(ResolveLogPath());
}

void OnKeyboardMessage(
    DWORD key,
    WORD /*repeats*/,
    BYTE /*scanCode*/,
    BOOL /*isExtended*/,
    BOOL /*isWithAlt*/,
    BOOL wasDownBefore,
    BOOL isUpNow) {
    g_mod.OnKeyEvent(static_cast<uint32_t>(key), wasDownBefore != FALSE, isUpNow != FALSE);
}

void OnPluginUnload() {
    carsleep::Logger::Instance().Info("Plugin unload callback invoked; cleaning up HUD prompts.");
    g_mod.Shutdown();
}

void ScriptMain() {
    EnsureLoggerInitialized();
    carsleep::Logger::Instance().Info("ScriptMain started on ViceHook script fiber.");

    g_mod.Initialize();

    for (;;) {
        g_mod.Tick();
        WAIT(0);
    }
}

}  // namespace

// Optional ViceHook >= 0.9.1 hook called right after LoadLibrary, outside the Windows loader lock.
extern "C" __declspec(dllexport) void ViceHookOnLoad() {
    EnsureLoggerInitialized();
    carsleep::Logger::Instance().Info("CarSleep.asi loaded via ViceHookOnLoad().");
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID /*reserved*/) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);

        scriptRegister(module, ScriptMain);
        keyboardHandlerRegister(OnKeyboardMessage);

        if (HMODULE vh = GetModuleHandleW(L"ViceHook.dll")) {
            auto registerUnload = reinterpret_cast<UnloadHandlerRegisterFn>(
                GetProcAddress(vh, "unloadHandlerRegister"));
            if (registerUnload) {
                registerUnload(module, OnPluginUnload);
            }
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(OnKeyboardMessage);
        scriptUnregister(module);
        carsleep::Logger::Instance().Shutdown();
    }
    return TRUE;
}
