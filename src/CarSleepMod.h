#pragma once

#include <atomic>
#include <cstdint>
#include <optional>

#include "GameBridge.h"
#include "Localization.h"
#include "RestRecord.h"

namespace carsleep {

enum class SleepState {
    Idle,           // Player is not standing near an eligible vehicle's rear door
    PromptVisible,  // Prompt is shown; waiting for interaction key or prompt press
    EnteringRear,   // Playing TASK_ENTER_VEHICLE onto rear seat (left=1, right=2)
    SleepDialog,    // Sitting on rear seat; showing GTA 6-style clock + Alarm/Sleep/Back UI
    Sleeping,       // Smooth fade-out -> advance clock & restore rested state -> fade-in
    ExitingRear     // Playing TASK_LEAVE_VEHICLE after user pressed "Zurück"
};

struct ModConfig {
    uint32_t triggerVk = 'E';             // Default keyboard trigger ('E' / 0x45)
    uint64_t scanIntervalMs = 100;        // Vehicle scan cadence (10 Hz)
    uint64_t enterTimeoutMs = 10000;      // Abort entering if blocked for > 10s
    uint64_t enterSettleMs = 350;         // Brief settle after sitting so door finishes closing
    uint64_t exitTimeoutMs = 5000;        // Safety timeout while exiting back seat
    uint64_t exitReopenCooldownMs = 2000; // Cooldown after stepping out before showing prompt again
    uint64_t sleepPreFadeMs = 850;        // Watch character lean back & doze off before screen fades out
    uint64_t fadeOutMs = 900;             // Smooth fade to black duration
    uint64_t sleepHoldMs = 700;           // Hold black screen while time skips
    uint64_t fadeInMs = 950;              // Smooth fade back in duration (ped sits upright near the end)
    uint64_t postSleepGuardMs = 20000;    // Guard window to beat delayed game fatigue tick after clock skip
    uint64_t postSleepCheckMs = 500;      // Poll cadence during post-sleep guard window
    RearZoneConfig rearZone{};
};

class CarSleepMod {
public:
    struct SleepOption {
        int index;       // 0=Morning, 1=Noon, 2=Evening, 3=Night
        int targetHour;  // 7, 12, 19, 0
    };

    CarSleepMod() = default;

    void Initialize();
    void Shutdown();

    // Called once per game frame from the script fiber.
    void Tick();

    // Called from ViceHook's KeyboardHandler (script thread). Never calls natives.
    void OnKeyEvent(uint32_t vk, bool wasDownBefore, bool isUpNow);

    SleepState State() const { return m_state; }

private:
    void TransitionTo(SleepState nextState);
    void TickIdleOrPrompt(Ped playerPed, uint64_t now);
    void TickEnteringRear(Ped playerPed, uint64_t now);
    void TickSleepDialog(Ped playerPed, uint64_t now);
    void TickSleeping(Ped playerPed, uint64_t now);
    void TickExitingRear(Ped playerPed, uint64_t now);

    void RefreshLanguageIfNeeded(uint64_t now, bool force = false);
    const LocalizedStrings& Strings() const;

    void StartEnteringRear(Ped playerPed, const VehicleCandidate& target, const Vec3& playerPos);
    void OpenSleepDialogForCurrentClock();
    void TickPostSleepRestedGuard(Ped playerPed, uint64_t now);
    void ClearPendingInputs();

    static int DefaultOptionIndexForHour(int currentHour);
    static const SleepOption& GetSleepOption(int index);
    static const char* StateName(SleepState state);

    GameBridge m_bridge;
    RestRecord m_restRecord;
    ModConfig m_config{};
    SleepState m_state = SleepState::Idle;

    std::optional<VehicleCandidate> m_currentTarget;
    Vehicle m_activeVehicle{};
    uint64_t m_activeVehicleModelKey = 0;
    int m_targetSeat = 1;
    int m_selectedOptionIndex = 0;

    uint64_t m_lastScanMs = 0;
    uint64_t m_lastLangCheckMs = 0;
    uint32_t m_currentLanguageHash = 0;
    bool m_languageInitialized = false;
    uint64_t m_lastTickMs = 0;
    uint64_t m_stateActiveElapsedMs = 0;
    uint64_t m_seatedDetectedMs = 0;
    uint64_t m_exitCooldownUntilMs = 0;
    bool m_sleepAnimStarted = false;
    bool m_sleepAnimFallbackTried = false;
    bool m_sleepAnimStoppedForWake = false;
    bool m_sleepEffectsApplied = false;

    uint64_t m_postSleepGuardUntilMs = 0;
    uint64_t m_lastPostSleepCheckMs = 0;
    float m_expectedRestedMaxStamina = -1.0f;
    int m_postSleepGuardCharHash = 0;
    bool m_postSleepOnFootReapplied = false;

    std::atomic<bool> m_pendingConfirm{false};
    std::atomic<bool> m_pendingCancel{false};
    std::atomic<bool> m_pendingOptionUp{false};
    std::atomic<bool> m_pendingOptionDown{false};
    std::atomic<bool> m_pendingPauseHide{false};
    std::atomic<bool> m_lastInputWasGamepad{false};
    uint64_t m_pauseOverlayHideUntilMs = 0;
    uint64_t m_lastOptionPressMs = 0;
    uint64_t m_phoneAwayAtMs = 0;
    bool m_phoneOut = false;
};

}  // namespace carsleep
