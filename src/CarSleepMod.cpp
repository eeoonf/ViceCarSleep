#include "CarSleepMod.h"
#include "Logger.h"
#include "PadGate.h"

#include <windows.h>
#include "main.h"

#include <cstdio>

namespace carsleep {

namespace {

constexpr int kSleepOptionCount = 4;
constexpr uint64_t kLanguagePollIntervalMs = 1000;
constexpr uint64_t kPadHoldLeaseMs = 200;    // The D-Pad goes back to the game this soon after the last dialog frame
constexpr uint64_t kAfterPhoneMs = 500;      // The press that put the phone away is not for the car
constexpr uint64_t kSameOptionPressMs = 120; // One press heard both through ViceHook and from the game's pad

constexpr CarSleepMod::SleepOption kSleepOptions[kSleepOptionCount] = {
    {0, 7},   // Morning (07:00)
    {1, 12},  // Noon    (12:00)
    {2, 19},  // Evening (19:00)
    {3, 0},   // Night   (00:00)
};

}  // namespace

void CarSleepMod::Initialize() {
    m_bridge.Initialize();
    m_state = SleepState::Idle;
    m_currentTarget.reset();
    m_activeVehicle = Vehicle{};
    m_activeVehicleModelKey = 0;
    m_targetSeat = 1;
    m_selectedOptionIndex = 0;
    m_lastScanMs = 0;
    m_lastLangCheckMs = 0;
    m_currentLanguageHash = 0;
    m_languageInitialized = false;
    m_lastTickMs = GetTickCount64();
    m_stateActiveElapsedMs = 0;
    m_seatedDetectedMs = 0;
    m_exitCooldownUntilMs = 0;
    m_sleepAnimStarted = false;
    m_sleepAnimFallbackTried = false;
    m_sleepAnimStoppedForWake = false;
    m_sleepEffectsApplied = false;
    m_postSleepGuardUntilMs = 0;
    m_lastPostSleepCheckMs = 0;
    m_expectedRestedMaxStamina = -1.0f;
    m_postSleepGuardCharHash = 0;
    m_postSleepOnFootReapplied = false;
    m_pauseOverlayHideUntilMs = 0;
    m_pendingPauseHide.store(false, std::memory_order_release);
    m_lastInputWasGamepad.store(m_bridge.IsGamepadActive(), std::memory_order_release);
    ClearPendingInputs();

    RefreshLanguageIfNeeded(GetTickCount64(), true);

    Logger::Instance().Info(
        "CarSleepMod initialized (rear-seat animation + localized GTA 6 sleep dialog + owned/last-vehicle filter).");
}

void CarSleepMod::Shutdown() {
    PadGate::Uninstall();
    m_bridge.Shutdown();
    m_currentTarget.reset();
    m_activeVehicle = Vehicle{};
    m_postSleepGuardUntilMs = 0;
    m_expectedRestedMaxStamina = -1.0f;
    m_postSleepGuardCharHash = 0;
    m_state = SleepState::Idle;
    ClearPendingInputs();
}

void CarSleepMod::RefreshLanguageIfNeeded(uint64_t now, bool force) {
    if (!force && (now - m_lastLangCheckMs < kLanguagePollIntervalMs)) {
        return;
    }
    m_lastLangCheckMs = now;

    const uint32_t langHash = m_bridge.GetGameLanguageHash();
    if (!m_languageInitialized || langHash != m_currentLanguageHash) {
        m_languageInitialized = true;
        m_currentLanguageHash = langHash;
        const LocalizedStrings& loc = Localization::Get(langHash);
        Logger::Instance().Info("Game language detected: hash=0x%08X (%s)", langHash, loc.langCode);
    }
}

const LocalizedStrings& CarSleepMod::Strings() const {
    return Localization::Get(m_currentLanguageHash);
}

void CarSleepMod::ClearPendingInputs() {
    m_pendingConfirm.store(false, std::memory_order_release);
    m_pendingCancel.store(false, std::memory_order_release);
    m_pendingOptionUp.store(false, std::memory_order_release);
    m_pendingOptionDown.store(false, std::memory_order_release);
}

void CarSleepMod::OnKeyEvent(uint32_t vk, bool wasDownBefore, bool isUpNow) {
    // Only act on fresh key-down edges (ignore key repeats and key-up).
    if (isUpNow || wasDownBefore) {
        return;
    }

    // Track whether the player is currently using a gamepad or keyboard so icons update live.
    const bool isGamepadButton = (vk >= VK_GAMEPAD_A && vk <= VK_GAMEPAD_LEFT_THUMBSTICK_LEFT);
    m_lastInputWasGamepad.store(isGamepadButton, std::memory_order_release);

    if (m_state == SleepState::PromptVisible) {
        if (vk == m_config.triggerVk || vk == VK_GAMEPAD_A) {
            m_pendingConfirm.store(true, std::memory_order_release);
        }
        return;
    }

    if (m_state == SleepState::EnteringRear) {
        if (vk == VK_GAMEPAD_B || vk == VK_BACK || vk == VK_ESCAPE) {
            m_pendingCancel.store(true, std::memory_order_release);
        }
        return;
    }

    if (m_state == SleepState::SleepDialog) {
        // When the player opens the Pause Menu, Settings, or Map, suppress our overlay immediately
        // on this frame so ViceHook flushes the overlay clear before GTA pauses scripts.
        if (vk == VK_GAMEPAD_MENU || vk == VK_GAMEPAD_VIEW || vk == VK_ESCAPE || vk == 'P' || vk == 'M') {
            m_pendingPauseHide.store(true, std::memory_order_release);
            return;
        }

        if (vk == VK_UP || vk == VK_GAMEPAD_DPAD_UP) {
            m_pendingOptionUp.store(true, std::memory_order_release);
        } else if (vk == VK_DOWN || vk == VK_GAMEPAD_DPAD_DOWN) {
            m_pendingOptionDown.store(true, std::memory_order_release);
        } else if (vk == VK_GAMEPAD_A || vk == m_config.triggerVk || vk == VK_RETURN) {
            m_pendingConfirm.store(true, std::memory_order_release);
        } else if (vk == VK_GAMEPAD_B || vk == VK_BACK) {
            m_pendingCancel.store(true, std::memory_order_release);
        }
    }
}

int CarSleepMod::DefaultOptionIndexForHour(int currentHour) {
    // Pick the next sensible wake-up time of day:
    // 16:00-23:59 (late afternoon/evening) -> Morning (07:00)
    // 00:00-04:59 (middle of the night)    -> Noon    (12:00)
    // 05:00-10:59 (morning)                -> Evening (19:00)
    // 11:00-15:59 (midday/early afternoon) -> Night   (00:00)
    if (currentHour >= 16 || currentHour < 0) return 0;
    if (currentHour < 5) return 1;
    if (currentHour < 11) return 2;
    return 3;
}

const CarSleepMod::SleepOption& CarSleepMod::GetSleepOption(int index) {
    const int wrapped = ((index % kSleepOptionCount) + kSleepOptionCount) % kSleepOptionCount;
    return kSleepOptions[wrapped];
}

const char* CarSleepMod::StateName(SleepState state) {
    switch (state) {
        case SleepState::Idle:
            return "Idle";
        case SleepState::PromptVisible:
            return "PromptVisible";
        case SleepState::EnteringRear:
            return "EnteringRear";
        case SleepState::SleepDialog:
            return "SleepDialog";
        case SleepState::Sleeping:
            return "Sleeping";
        case SleepState::ExitingRear:
            return "ExitingRear";
    }
    return "Unknown";
}

void CarSleepMod::TransitionTo(SleepState nextState) {
    if (m_state == nextState) {
        return;
    }

    const SleepState prev = m_state;

    if (prev == SleepState::PromptVisible && nextState != SleepState::PromptVisible) {
        m_bridge.HideRestPrompt();
    }
    if (prev == SleepState::SleepDialog && nextState != SleepState::SleepDialog) {
        m_bridge.HideSleepDialogPrompts();
    }

    m_state = nextState;
    m_stateActiveElapsedMs = 0;
    ClearPendingInputs();

    if (nextState == SleepState::EnteringRear) {
        m_seatedDetectedMs = 0;
    } else if (nextState == SleepState::Sleeping) {
        m_sleepAnimStarted = false;
        m_sleepAnimFallbackTried = false;
        m_sleepAnimStoppedForWake = false;
        m_sleepEffectsApplied = false;
    } else if (nextState == SleepState::Idle) {
        m_restRecord.Relax();
        m_bridge.StopSeatedSleepAnim(m_bridge.GetPlayerPed());
        m_activeVehicle = Vehicle{};
        m_activeVehicleModelKey = 0;
    }

    Logger::Instance().Info("State transition: %s -> %s", StateName(prev), StateName(nextState));
}

void CarSleepMod::StartEnteringRear(Ped playerPed, const VehicleCandidate& target, const Vec3& playerPos) {
    const int seat = m_bridge.ChooseFreeRearSeat(target);
    if (seat < 0) {
        Logger::Instance().Warn("Rear seats of vehicle 0x%016llX are occupied; cannot enter.",
                                static_cast<unsigned long long>(target.modelKey));
        m_bridge.ShowNotification(Strings().rearSeatOccupiedToast);
        m_exitCooldownUntilMs = GetTickCount64() + 1500;
        TransitionTo(SleepState::Idle);
        return;
    }

    m_activeVehicle = target.handle;
    m_activeVehicleModelKey = target.modelKey;
    m_targetSeat = seat;

    Logger::Instance().Info(
        "Entering rear seat %d (%s) of vehicle 0x%016llX (lastVeh=%d, missionEnt=%d, blip=%d, lock=%d, "
        "playerPos=(%.2f, %.2f, %.2f), local=(%.2f, %.2f, %.2f))",
        seat,
        target.isLeftSide ? "left" : "right",
        static_cast<unsigned long long>(target.modelKey),
        target.isLastVehicle ? 1 : 0,
        target.isMissionEntity ? 1 : 0,
        target.blipId,
        target.lockStatus,
        playerPos.x,
        playerPos.y,
        playerPos.z,
        target.playerLocalOffset.x,
        target.playerLocalOffset.y,
        target.playerLocalOffset.z);

    TransitionTo(SleepState::EnteringRear);
    m_bridge.TaskEnterVehicleSeat(playerPed, target.handle, seat, static_cast<int>(m_config.enterTimeoutMs));
}

void CarSleepMod::OpenSleepDialogForCurrentClock() {
    const GameClock clock = m_bridge.GetGameClock();
    m_selectedOptionIndex = DefaultOptionIndexForHour(clock.hours);
    const SleepOption& opt = GetSleepOption(m_selectedOptionIndex);

    // Preload the seated fall-asleep animation while the player selects the wake-up time.
    m_bridge.PreloadSeatedSleepAnim(m_bridge.GetPlayerPed());
    PadGate::Forget();         // Presses from before the dialog are not choices.
    m_restRecord.Prepare();    // The last-sleep record is looked for while the player chooses.

    Logger::Instance().Info(
        "Opened sleep dialog at %02d:%02d -> default option '%s' (%02d:00)",
        clock.hours,
        clock.minutes,
        Strings().optionNames[opt.index],
        opt.targetHour);

    TransitionTo(SleepState::SleepDialog);
}

void CarSleepMod::TickIdleOrPrompt(Ped playerPed, uint64_t now) {
    if (now < m_exitCooldownUntilMs) {
        m_currentTarget.reset();
        TransitionTo(SleepState::Idle);
        return;
    }

    if (!m_bridge.IsPlayerEligibleOnFoot(playerPed)) {
        m_currentTarget.reset();
        TransitionTo(SleepState::Idle);
        return;
    }

    // With the phone in hand A opens an app and B leaves it. Taken for the rear door, A sent the player into the car and B
    // cleared his tasks, which put the phone away under the game's phone script; the script then took it out again.
    const bool phoneOut = m_bridge.IsPhoneOut(playerPed);
    if (phoneOut != m_phoneOut) {
        m_phoneOut = phoneOut;
        Logger::Instance().Info(phoneOut ? "Phone out: no rear-seat prompt." : "Phone put away.");
    }
    if (phoneOut) m_phoneAwayAtMs = now + kAfterPhoneMs;
    if (now < m_phoneAwayAtMs) {
        m_currentTarget.reset();
        TransitionTo(SleepState::Idle);
        return;
    }

    const Vec3 playerPos = m_bridge.GetEntityCoords(playerPed);

    if (now - m_lastScanMs >= m_config.scanIntervalMs) {
        m_lastScanMs = now;
        m_currentTarget = m_bridge.FindNearbyRearSeatVehicle(playerPos, m_config.rearZone);
    } else if (m_currentTarget.has_value() && !m_bridge.DoesEntityExist(m_currentTarget->handle)) {
        m_currentTarget.reset();
    }

    if (!m_currentTarget.has_value()) {
        TransitionTo(SleepState::Idle);
        return;
    }

    const LocalizedStrings& loc = Strings();
    // Only now, with the game long running, so that hooks other mods put on the pad at start-up are already in place.
    PadGate::Install(getGameBase());
    PromptSight::Init(getGameBase());
    TransitionTo(SleepState::PromptVisible);
    m_bridge.ShowRestPrompt(loc.restPromptNative, loc.restPromptOverlay);

    const bool nativePressed = m_bridge.PollNativePromptPressed();
    const bool keyPressed = m_pendingConfirm.exchange(false, std::memory_order_acq_rel);
    if (nativePressed || keyPressed) {
        StartEnteringRear(playerPed, *m_currentTarget, playerPos);
    }
}

void CarSleepMod::TickEnteringRear(Ped playerPed, uint64_t now) {
    if (!m_bridge.IsPlayerAlive(playerPed) || !m_bridge.DoesEntityExist(m_activeVehicle)) {
        TransitionTo(SleepState::Idle);
        return;
    }

    if (m_bridge.GetEntitySpeed(m_activeVehicle) > 1.5f) {
        Logger::Instance().Info("Aborted entering rear seat: vehicle started moving.");
        TransitionTo(SleepState::Idle);
        return;
    }

    if (m_pendingCancel.exchange(false, std::memory_order_acq_rel)) {
        Logger::Instance().Info("Player cancelled entering rear seat.");
        m_bridge.ClearPedTasks(playerPed);
        m_exitCooldownUntilMs = now + 1200;
        TransitionTo(SleepState::Idle);
        return;
    }

    if (m_bridge.IsPedSittingInVehicle(playerPed, m_activeVehicle)) {
        if (m_seatedDetectedMs == 0) {
            m_seatedDetectedMs = now;
        } else if (now - m_seatedDetectedMs >= m_config.enterSettleMs) {
            OpenSleepDialogForCurrentClock();
        }
        return;
    }

    m_seatedDetectedMs = 0;

    if (m_stateActiveElapsedMs >= m_config.enterTimeoutMs) {
        Logger::Instance().Warn("Timed out waiting for player to enter rear seat %d.", m_targetSeat);
        m_bridge.ClearPedTasks(playerPed);
        TransitionTo(SleepState::Idle);
    }
}

void CarSleepMod::TickSleepDialog(Ped playerPed, uint64_t now) {
    if (!m_bridge.IsPlayerAlive(playerPed) || !m_bridge.DoesEntityExist(m_activeVehicle) ||
        !m_bridge.IsPedInAnyVehicle(playerPed)) {
        TransitionTo(SleepState::Idle);
        return;
    }

    if (m_bridge.GetEntitySpeed(m_activeVehicle) > 1.0f) {
        Logger::Instance().Info("Closing sleep dialog: vehicle is moving.");
        TransitionTo(SleepState::Idle);
        return;
    }

    // If the player just pressed Pause / Map / Settings, immediately hide prompts & skip drawing
    // this frame so the overlay is flushed empty before the game pauses the script thread.
    if (m_pendingPauseHide.exchange(false, std::memory_order_acq_rel)) {
        m_pauseOverlayHideUntilMs = now + 250;
        m_bridge.HideSleepDialogPrompts();
        return;
    }

    if (now < m_pauseOverlayHideUntilMs || !m_bridge.IsGameplayHudVisible()) {
        m_bridge.HideSleepDialogPrompts();
        return;
    }

    m_bridge.BlockSleepDialogInputs();

    const LocalizedStrings& loc = Strings();

    PadGate::Hold(now + kPadHoldLeaseMs);
    const bool padUp = PadGate::TakeUp();
    const bool padDown = PadGate::TakeDown();
    bool optionUp = m_pendingOptionUp.exchange(false, std::memory_order_acq_rel) || padUp;
    bool optionDown = m_pendingOptionDown.exchange(false, std::memory_order_acq_rel) || padDown;
    if ((optionUp || optionDown) && now - m_lastOptionPressMs < kSameOptionPressMs) {
        optionUp = optionDown = false;
    }
    if (optionUp || optionDown) m_lastOptionPressMs = now;

    if (optionUp) {
        m_selectedOptionIndex = (m_selectedOptionIndex + kSleepOptionCount - 1) % kSleepOptionCount;
        Logger::Instance().Info("Sleep option changed -> '%s'", loc.sleepUntilPrompts[m_selectedOptionIndex]);
    }
    if (optionDown) {
        m_selectedOptionIndex = (m_selectedOptionIndex + 1) % kSleepOptionCount;
        Logger::Instance().Info("Sleep option changed -> '%s'", loc.sleepUntilPrompts[m_selectedOptionIndex]);
    }

    const SleepOption& opt = GetSleepOption(m_selectedOptionIndex);
    const GameClock clock = m_bridge.GetGameClock();

    char clockBuf[32];
    Localization::FormatClock(loc, clock.hours, clock.minutes, clockBuf, sizeof(clockBuf));

    const char* promptText = loc.sleepUntilPrompts[opt.index];
    const bool useGamepadIcons = m_lastInputWasGamepad.load(std::memory_order_acquire);

    m_bridge.ShowSleepDialogPrompts(promptText, loc.backPrompt);
    m_bridge.DrawSleepDialogOverlay(clockBuf, loc.alarmLabel, promptText, loc.backPrompt, useGamepadIcons);

    const bool confirmPressed =
        m_pendingConfirm.exchange(false, std::memory_order_acq_rel) || m_bridge.PollSleepConfirmPromptPressed();
    const bool cancelPressed =
        m_pendingCancel.exchange(false, std::memory_order_acq_rel) || m_bridge.PollSleepBackPromptPressed();

    if (confirmPressed) {
        Logger::Instance().Info("Player confirmed sleep: '%s' (target %02d:00)", loc.optionNames[opt.index], opt.targetHour);
        TransitionTo(SleepState::Sleeping);
        return;
    }

    if (cancelPressed) {
        Logger::Instance().Info("Player pressed Back in sleep dialog; exiting rear seat.");
        TransitionTo(SleepState::ExitingRear);
        m_bridge.TaskLeaveVehicle(playerPed, m_activeVehicle);
    }
}

void CarSleepMod::TickSleeping(Ped playerPed, uint64_t now) {
    m_bridge.BlockAllMenuInputs();
    PadGate::Hold(now + kPadHoldLeaseMs);

    const uint64_t elapsed = m_stateActiveElapsedMs;
    const uint64_t preFadeEnd = m_config.sleepPreFadeMs;
    const uint64_t fadeOutEnd = preFadeEnd + m_config.fadeOutMs;
    const uint64_t holdEnd = fadeOutEnd + m_config.sleepHoldMs;
    const uint64_t wakeAnimStart = holdEnd + (m_config.fadeInMs / 2);
    const uint64_t totalMs = holdEnd + m_config.fadeInMs;

    const LocalizedStrings& loc = Strings();
    const SleepOption& opt = GetSleepOption(m_selectedOptionIndex);

    char targetClockBuf[32];
    Localization::FormatClock(loc, opt.targetHour, 0, targetClockBuf, sizeof(targetClockBuf));

    // Phase 1: Start seated fall-asleep animation right away so the player sees the character doze off.
    if (!m_sleepAnimStarted && elapsed < fadeOutEnd) {
        if (m_bridge.StartSeatedSleepAnim(playerPed, true)) {
            m_sleepAnimStarted = true;
        }
    } else if (m_sleepAnimStarted && !m_sleepAnimFallbackTried && !m_sleepAnimStoppedForWake &&
               elapsed >= 180 && elapsed < fadeOutEnd) {
        m_sleepAnimFallbackTried = true;
        if (!m_bridge.IsSeatedSleepAnimPlaying(playerPed)) {
            Logger::Instance().Info("Upper-body sleep flag inactive; retrying with full secondary sleep flag (0x21).");
            m_bridge.StartSeatedSleepAnim(playerPed, false);
        }
    }

    float alpha = 0.0f;
    if (elapsed < preFadeEnd) {
        alpha = 0.0f;
    } else if (elapsed < fadeOutEnd) {
        alpha = static_cast<float>(elapsed - preFadeEnd) / static_cast<float>(m_config.fadeOutMs);
    } else if (elapsed < holdEnd) {
        alpha = 1.0f;
        if (!m_sleepEffectsApplied) {
            m_sleepEffectsApplied = true;
            const GameClock before = m_bridge.GetGameClock();
            m_bridge.AdvanceClockToHour(opt.targetHour, 0);
            const float restedMaxStamina = m_bridge.RestoreRestedState(playerPed);
            m_restRecord.Slept(now);
            const GameClock after = m_bridge.GetGameClock();

            m_expectedRestedMaxStamina = restedMaxStamina;
            m_postSleepGuardCharHash = m_bridge.GetPlayerCharacterHash();
            m_postSleepGuardUntilMs = now + m_config.postSleepGuardMs;
            m_lastPostSleepCheckMs = now;
            m_postSleepOnFootReapplied = false;

            Logger::Instance().Info(
                "Slept in vehicle 0x%016llX (%s): clock %02d:%02d -> %02d:%02d",
                static_cast<unsigned long long>(m_activeVehicleModelKey),
                loc.optionNames[opt.index],
                before.hours,
                before.minutes,
                after.hours,
                after.minutes);
        }
    } else if (elapsed < totalMs) {
        alpha = 1.0f - (static_cast<float>(elapsed - holdEnd) / static_cast<float>(m_config.fadeInMs));
        // Smoothly sit back upright halfway through fade-in so the player watches the character wake up.
        if (!m_sleepAnimStoppedForWake && elapsed >= wakeAnimStart) {
            m_sleepAnimStoppedForWake = true;
            m_bridge.StopSeatedSleepAnim(playerPed);
        }
    } else {
        if (!m_sleepAnimStoppedForWake) {
            m_sleepAnimStoppedForWake = true;
            m_bridge.StopSeatedSleepAnim(playerPed);
        }

        char toast[128];
        std::snprintf(toast, sizeof(toast), loc.restedToastFmt, targetClockBuf);
        m_bridge.ShowNotification(toast);

        // Close the sleep dialog & clock pill cleanly right after waking up so phone messages / HUD are clear.
        TransitionTo(SleepState::Idle);
        return;
    }

    m_bridge.DrawSleepFadeOverlay(alpha, loc.sleepingTitles[opt.index], targetClockBuf);
}

void CarSleepMod::TickExitingRear(Ped playerPed, uint64_t now) {
    if (!m_bridge.IsPlayerAlive(playerPed) || !m_bridge.IsPedInAnyVehicle(playerPed)) {
        m_exitCooldownUntilMs = now + m_config.exitReopenCooldownMs;
        TransitionTo(SleepState::Idle);
        return;
    }

    if (m_stateActiveElapsedMs >= m_config.exitTimeoutMs) {
        Logger::Instance().Warn("Timed out waiting for player to exit rear seat; returning to Idle.");
        m_exitCooldownUntilMs = now + m_config.exitReopenCooldownMs;
        TransitionTo(SleepState::Idle);
    }
}

void CarSleepMod::TickPostSleepRestedGuard(Ped playerPed, uint64_t now) {
    if (m_postSleepGuardUntilMs == 0) {
        return;
    }
    if (now >= m_postSleepGuardUntilMs) {
        m_postSleepGuardUntilMs = 0;
        return;
    }
    if (now - m_lastPostSleepCheckMs < m_config.postSleepCheckMs) {
        return;
    }
    m_lastPostSleepCheckMs = now;

    if (!m_bridge.IsPlayerAlive(playerPed)) {
        m_postSleepGuardUntilMs = 0;
        return;
    }
    if (m_postSleepGuardCharHash != 0 && m_bridge.GetPlayerCharacterHash() != m_postSleepGuardCharHash) {
        // Player switched character; stop guarding the previous character's stamina cap.
        m_postSleepGuardUntilMs = 0;
        return;
    }

    const bool justSteppedOut = (!m_postSleepOnFootReapplied && !m_bridge.IsPedInAnyVehicle(playerPed));
    if (justSteppedOut) {
        m_postSleepOnFootReapplied = true;
    }

    m_bridge.ReassertRestedStateIfPenalized(playerPed, m_expectedRestedMaxStamina, justSteppedOut);
}

void CarSleepMod::Tick() {
    const uint64_t now = GetTickCount64();
    // Clamp per-frame delta so pausing the game does not falsely expire active timers/fades.
    const uint64_t rawDt = (m_lastTickMs > 0 && now >= m_lastTickMs) ? (now - m_lastTickMs) : 0;
    const uint64_t clampedDt = (rawDt > 250) ? 250 : rawDt;
    m_lastTickMs = now;
    m_stateActiveElapsedMs += clampedDt;

    RefreshLanguageIfNeeded(now);
    const Ped playerPed = m_bridge.GetPlayerPed();

    if (PadGate::TakeAnyPress()) {
        m_lastInputWasGamepad.store(true, std::memory_order_release);
    }
    m_restRecord.Tick(now, m_bridge.GetPlayedLead(), m_bridge.IsPlayerAlive(playerPed));
    if (m_state != SleepState::Sleeping) {
        TickPostSleepRestedGuard(playerPed, now);
    }

    switch (m_state) {
        case SleepState::Idle:
        case SleepState::PromptVisible:
            TickIdleOrPrompt(playerPed, now);
            break;
        case SleepState::EnteringRear:
            TickEnteringRear(playerPed, now);
            break;
        case SleepState::SleepDialog:
            TickSleepDialog(playerPed, now);
            break;
        case SleepState::Sleeping:
            TickSleeping(playerPed, now);
            break;
        case SleepState::ExitingRear:
            TickExitingRear(playerPed, now);
            break;
    }
}

}  // namespace carsleep
