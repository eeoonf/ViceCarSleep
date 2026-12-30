#pragma once

#include "PromptSight.h"

#include <cstdint>
#include <optional>
#include <string>

#include "types.h"

namespace carsleep {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct GameClock {
    int hours = 0;
    int minutes = 0;
    int seconds = 0;
};

struct RearZoneConfig {
    float scanRadius = 8.0f;
    float maxVehicleSpeedMps = 0.35f;
    float minLocalY = -1.85f;
    float maxLocalY = -0.10f;
    float minAbsLocalX = 0.75f;
    float maxAbsLocalX = 2.45f;
    float maxAbsLocalZ = 1.40f;
    int minPassengers = 2;  // Driver (-1) + front passenger (0) + at least 1 rear passenger (>= 1)
    int minDoors = 5;       // RAGE counts hood + trunk too: 2-door cars report <= 4, 4-door cars report 5-6
};

struct VehicleCandidate {
    Vehicle handle{};
    uint64_t modelKey = 0;
    Vec3 vehiclePos{};
    Vec3 playerLocalOffset{};
    float speedMps = 0.0f;
    float distanceToRearDoor = 0.0f;
    int maxPassengers = 0;
    int numDoors = -1;
    int lockStatus = -1;
    int blipId = 0;
    bool isLastVehicle = false;
    bool isMissionEntity = false;
    bool isLeftSide = true;
    bool rearSeatsFree = true;
};

// Encapsulates all ViceHook & RAGE-engine calls so mod logic stays decoupled
// and Stage 4 (sky/clouds camera) can extend cleanly.
class GameBridge {
public:
    GameBridge() = default;
    ~GameBridge();

    GameBridge(const GameBridge&) = delete;
    GameBridge& operator=(const GameBridge&) = delete;

    // Must be called once from the script thread (after ViceHook has initialized).
    void Initialize();
    // Safe to call from script thread or ViceHook unload handler.
    void Shutdown();

    // ---- Player & Entity queries ----
    Ped GetPlayerPed() const;
    bool IsPlayerAlive(Ped ped) const;
    bool IsPlayerEligibleOnFoot(Ped ped) const;
    // The phone is in the player's hand: A and B belong to it.
    bool IsPhoneOut(Ped ped) const;
    bool IsPedInAnyVehicle(Ped ped) const;
    bool IsPedSittingInVehicle(Ped ped, Vehicle veh) const;
    bool IsPedGettingIntoVehicle(Ped ped) const;
    bool DoesEntityExist(Entity entity) const;
    Vec3 GetEntityCoords(Entity entity) const;
    uint64_t GetEntityModelKey(Entity entity) const;
    float GetEntitySpeed(Entity entity) const;
    Vec3 GetLocalOffsetFromWorldCoords(Entity entity, const Vec3& worldPos) const;

    // ---- Vehicle / Rear-seat detection & seating (Stage 2) ----
    std::optional<VehicleCandidate> FindNearbyRearSeatVehicle(const Vec3& playerPos, const RearZoneConfig& cfg) const;
    bool IsVehicleSeatFree(Vehicle veh, int seatIndex) const;
    int ChooseFreeRearSeat(const VehicleCandidate& candidate) const;
    void TaskEnterVehicleSeat(Ped ped, Vehicle veh, int seatIndex, int timeoutMs = 10000) const;
    void TaskLeaveVehicle(Ped ped, Vehicle veh) const;
    void ClearPedTasks(Ped ped) const;

    // ---- Seated Sleep Animation (Variant A: fallasleep on rear seat) ----
    void PreloadSeatedSleepAnim(Ped ped);
    bool StartSeatedSleepAnim(Ped ped, bool upperBodyOnly = true);
    bool IsSeatedSleepAnimPlaying(Ped ped) const;
    void StopSeatedSleepAnim(Ped ped);

    // ---- Clock, Language & Restoration (Stage 3) ----
    uint32_t GetGameLanguageHash() const;
    int GetPlayerCharacterHash() const;
    GameClock GetGameClock() const;
    void AdvanceClockToHour(int targetHour, int targetMinute = 0) const;
    // 0 = Jason, 1 = Lucia, -1 = neither, or the two are being switched.
    int GetPlayedLead() const;
    float RestoreRestedState(Ped ped) const;
    bool ReassertRestedStateIfPenalized(Ped ped, float& expectedMaxStamina, bool forceReapply = false) const;

    // ---- Input, Visibility & Pad info ----
    bool IsGamepadActive() const;
    bool IsGameplayHudVisible() const;
    void BlockSleepDialogInputs() const;
    void BlockAllMenuInputs() const;

    // ---- HUD Prompts & Sleep Dialog UI ----
    // Stage 1 exterior rest prompt ("Ausruhen / Schlafen").
    void ShowRestPrompt(const char* nativeLabel, const char* overlayLabel);
    void HideRestPrompt();
    bool PollNativePromptPressed();

    // Stage 3 in-car sleep dialog prompts (native A/B prompts + GTA 6-style clock/alarm badge).
    void ShowSleepDialogPrompts(const char* sleepActionLabel, const char* backLabel);
    void HideSleepDialogPrompts();
    bool PollSleepConfirmPromptPressed();
    bool PollSleepBackPromptPressed();
    void DrawSleepDialogOverlay(
        const char* formattedClock,
        const char* alarmLabel,
        const char* sleepActionLabel,
        const char* backLabel,
        bool useGamepadIcons) const;

    // Full-screen black fade overlay for smooth sleep transition (alpha in [0..1]).
    void DrawSleepFadeOverlay(float alpha, const char* centerTitle, const char* centerSubtitle) const;

    // Displays a short non-intrusive confirmation notification.
    void ShowNotification(const char* text) const;

    // ---- Future extension points (Stage 4) ----
    // Stage 4: TransitionSkyCameraUp / TransitionSkyCameraDown

private:
    using WorldGetAllFn = int (*)(int, Entity*, int);
    using HudPromptFn = int (*)(const char*);
    using HudPromptForFn = int (*)(const char*, uint32_t);
    using HudPromptPressedFn = BOOL (*)(int);
    using HudPromptShownFn = BOOL (*)(int);
    using HudPromptDeleteFn = void (*)(int);
    using HudNoticeFn = int (*)(int, const char*, float);
    using GetHookFeatureFn = int (*)(const char*);
    using GetTextWidthFn = float (*)(const char*, float);
    using GetTextWidthFontFn = float (*)(const char*, float, int);
    using DrawTextFontFn = void (*)(const char*, float, float, float, uint32_t, int, int);
    using CreateTextureFromPixelsFn = int (*)(const uint32_t*, int, int);
    using DrawImageFn = void (*)(int, float, float, float, float, float);
    using ReleaseTextureFn = void (*)(int);
    using GetPadKindFn = int (*)();
    using BlockGameInputFn = void (*)(uint32_t);
    using BlockGameKeyFn = void (*)(int);

    void ResolveOptionalExports();
    void ProbeNativeSupport();
    void CreateUiTextures();
    void ReleaseUiTextures();
    bool EvaluateVehicleCandidate(
        Vehicle veh,
        const Vec3& playerPos,
        const RearZoneConfig& cfg,
        Vehicle lastVehA,
        Vehicle lastVehB,
        VehicleCandidate& out) const;
    void WatchPrompt(const char* which, int handle, HiddenFor& sight);
    void DrawOverlayPrompt(const char* text) const;

    // Dynamically resolved ViceHook exports.
    WorldGetAllFn m_worldGetAll = nullptr;
    HudPromptFn m_hudPrompt = nullptr;
    HudPromptForFn m_hudPromptFor = nullptr;
    HudPromptPressedFn m_hudPromptPressed = nullptr;
    HudPromptShownFn m_hudPromptShown = nullptr;
    HudPromptDeleteFn m_hudPromptDelete = nullptr;
    HudNoticeFn m_hudNotice = nullptr;
    GetHookFeatureFn m_getHookFeature = nullptr;
    GetTextWidthFn m_getTextWidth = nullptr;
    GetTextWidthFontFn m_getTextWidthFont = nullptr;
    DrawTextFontFn m_drawTextFont = nullptr;
    CreateTextureFromPixelsFn m_createTextureFromPixels = nullptr;
    DrawImageFn m_drawImage = nullptr;
    ReleaseTextureFn m_releaseTexture = nullptr;
    GetPadKindFn m_getPadKind = nullptr;
    BlockGameInputFn m_blockGameInput = nullptr;
    BlockGameKeyFn m_blockGameKey = nullptr;

    // Cached feature/native availability.
    bool m_hasWorldGetAll = false;
    bool m_hasHudPrompt = false;
    bool m_hasHudPromptFor = false;
    bool m_hasHudNotice = false;
    bool m_hasIsGameplayCamRendering = false;
    bool m_hasIsLoadingScreenActive = false;
    bool m_hasIsPedMale = false;
    bool m_hasPhoneTask = false;
    bool m_hasPhoneInHand = false;
    bool m_hasAnimDictNatives = false;
    bool m_hasPlayScriptedAnim = false;
    bool m_hasStopAnimTask = false;
    bool m_hasIsEntityPlayingAnim = false;
    bool m_hasGetOffsetFromEntity = false;
    bool m_hasGetClosestVehicle = false;
    bool m_hasMaxPassengers = false;
    bool m_hasNumDoors = false;
    bool m_hasSeatFree = false;
    bool m_hasDoorLockStatus = false;
    bool m_hasTaskEnterVehicle = false;
    bool m_hasTaskLeaveAnyVehicle = false;
    bool m_hasTaskLeaveVehicle = false;
    bool m_hasIsSittingInVehicle = false;
    bool m_hasGetCurrentLanguage = false;
    bool m_hasPlayersLastVehicle = false;
    bool m_hasPlayersLastVehicleB = false;
    bool m_hasGetBlipFromEntity = false;
    bool m_hasDoesBlipExist = false;
    bool m_hasIsMissionEntity = false;
    bool m_hasAdvanceClockTo = false;
    bool m_hasSetClockTime = false;
    bool m_hasRestoreStamina = false;
    bool m_hasStaminaMultipliers = false;
    bool m_hasGetStaminaRechargeMult = false;
    bool m_hasSetHealthRechargeMult = false;
    bool m_hasSetWellRested = false;
    bool m_hasSetPedRestedFlag = false;
    bool m_hasPostSleepPedFlag = false;
    bool m_hasSetCharNeedFloat = false;
    bool m_hasGetPlayerCharHash = false;
    bool m_hasClearPedBlood = false;
    bool m_hasClearPedStatusEffect = false;
    bool m_hasApplyPedStatusEffect = false;
    bool m_hasSetPedBlackboardBool = false;
    bool m_hasChargeFocus = false;
    bool m_hasClearFacialOverride = false;
    bool m_hasSetPedSweat = false;

    // Active exterior prompt state.
    int m_nativePromptHandle = 0;
    std::string m_activePromptLabel;
    bool m_nativePromptFailedOnce = false;

    // Active sleep dialog prompt handles (INPUT_CONTEXT_A + INPUT_CONTEXT_B).
    int m_sleepConfirmPromptHandle = 0;
    int m_sleepBackPromptHandle = 0;
    std::string m_activeSleepConfirmLabel;
    std::string m_activeSleepBackLabel;
    bool m_sleepDialogNativeFailed = false;
    HiddenFor m_sleepConfirmSight;
    HiddenFor m_sleepBackSight;

    // Procedural anti-aliased UI textures (zero external assets).
    int m_texClockPill = -1;
    int m_texDpadUpDown = -1;
    int m_texArrowsUpDown = -1;
    int m_texButtonA = -1;
    int m_texButtonB = -1;
    int m_texKeyConfirm = -1;
    int m_texKeyBack = -1;

    // Active seated sleep animation state.
    uint32_t m_activeSleepAnimDict = 0;
    uint32_t m_activeSleepAnimClip = 0;
    bool m_sleepAnimActive = false;
};

}  // namespace carsleep
