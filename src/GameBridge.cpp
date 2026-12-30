#include "GameBridge.h"
#include "ButtonIcons.h"
#include "Logger.h"

#include <windows.h>
#include "natives.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <vector>

namespace carsleep {

namespace {

constexpr uint64_t kNativeGetEntityModel = 0x6DEF2C9A2589560Cull;
constexpr uint64_t kNativeGetOffsetFromEntityGivenWorld = 0xD3651963B68394E5ull;
constexpr uint64_t kNativeGetMaxPassengers = 0xEA19D1F9563AA0E3ull;
constexpr uint64_t kNativeGetNumDoors = 0x187C68171888220Cull;
constexpr uint64_t kNativeIsSeatFree = 0x355B131B1FAD3E4Eull;
constexpr uint64_t kNativeGetDoorLockStatus = 0xB0DB962C379802EBull;
constexpr uint64_t kNativeGetCurrentLanguage = 0x397CA033246E825Aull;
constexpr uint64_t kNativeGetPlayersLastVehicle = 0xF4F4E615D069188Dull;
constexpr uint64_t kNativeGetPlayersLastVehicleB = 0x4696A1E656B0C1F5ull;
constexpr uint64_t kNativeGetBlipFromEntity = 0x4292902F92D3BE57ull;
constexpr uint64_t kNativeDoesBlipExist = 0xBF7F4C4E327D05E8ull;
constexpr uint64_t kNativeIsMissionEntity = 0xB24B442EEC7E6F09ull;
constexpr uint64_t kNativeTaskEnterVehicle = 0xB92F63573DF1AF55ull;
constexpr uint64_t kNativeTaskLeaveAnyVehicle = 0xC090DDB8AFB2AB20ull;
constexpr uint64_t kNativeTaskLeaveVehicle = 0x5B6F41FD2C24319Eull;
constexpr uint64_t kNativeIsPedSittingInVehicle = 0x86DCF03D57F755E2ull;
constexpr uint64_t kNativeAdvanceClockTimeTo = 0x1772F4E2FE7B8AF5ull;
constexpr uint64_t kNativeSetClockTime = 0x04D21127C5AD3A60ull;
constexpr uint64_t kNativeRestorePedStamina = 0x76405DE098A97F2Full;
constexpr uint64_t kNativeSetStaminaDepletionMult = 0x7A276DB410A5C2DDull;
constexpr uint64_t kNativeSetStaminaRechargeMult = 0xC5754B5BCBA36066ull;
constexpr uint64_t kNativeGetStaminaRechargeMult = 0x09CB540F1897814Dull;
constexpr uint64_t kNativeSetHealthRechargeMult = 0x57C5EAAF21E4E6F8ull;
constexpr uint64_t kNativeSetPlayerWellRested = 0x5C7300FDB87C96D6ull;
constexpr uint64_t kNativeSetPedRestedFlag = 0x560614D4B5362510ull;
constexpr uint64_t kNativePostSleepPedFlag = 0xF3EC1BE581569450ull;
constexpr uint64_t kNativeSetCharNeedFloat = 0x5599F0AA2537F0C7ull;
constexpr uint64_t kNativeGetPlayerCharHash = 0x6BB683FC651CCE47ull;
constexpr uint64_t kNativeClearPedBloodDamage = 0x5A5BA7E8701DD98Aull;
constexpr uint64_t kNativeClearPedStatusEffect = 0x82DF070BC4BF6B97ull;
constexpr uint64_t kNativeApplyPedStatusEffect = 0xE742272164C8B8F5ull;
constexpr uint64_t kNativeSetPedBlackboardBool = 0xE734F08A346BFE06ull;
constexpr uint64_t kNativeChargeSpecialAbility = 0x8C63A2329E25363Cull;
constexpr uint64_t kNativeClearFacialIdleOverride = 0xE114E7D08D9DA933ull;
constexpr uint64_t kNativeSetPedSweat = 0xA69C82E0D84FBFA0ull;

// Character fatigue/need & wake-up status-effect hashes from GTA VI's native bed sleep script.
constexpr uint32_t kSleepCharNeedHashA = 0x6B1510E2u;
constexpr uint32_t kSleepCharNeedHashB = 0x186C51D3u;
constexpr int kSleepClearEffectHashes[4] = {1413458616, 2028854094, -651744985, 1890023993};
constexpr int kSleepRestedEffectHash = -419870448;
constexpr int kSleepBlackboardBoolA = 1765278033;
constexpr int kSleepBlackboardBoolB = 249362149;
constexpr uint64_t kNativeIsGameplayCamRendering = 0xB7CB1BED799F158Eull;
constexpr uint64_t kNativeIsLoadingScreenActive = 0x6F9A64F38E2B40A7ull;
constexpr uint64_t kNativeIsPedRunningPhoneTask = 0x7D0DA88AD501AD08ull;
constexpr uint64_t kNativeGetPhoneModelForPed = 0xC9C4698B309482AEull;
constexpr uint64_t kNativeGetEntityInRightHand = 0x562E4C2A72A20A2Full;
constexpr uint64_t kNativeGetEntityInLeftHand = 0xECDA45FE2912BC38ull;
constexpr uint64_t kNativeIsPedMale = 0x8B7745B99260A055ull;
constexpr uint64_t kNativeRequestAnimDict = 0xCDE06B4B579D5D52ull;
constexpr uint64_t kNativeHasAnimDictLoaded = 0xFF64BF35D8009017ull;
constexpr uint64_t kNativeRemoveAnimDict = 0xAC5CC2B9B89CEBAFull;
constexpr uint64_t kNativePlayEntityScriptedAnim = 0xB818030E885E113Aull;
constexpr uint64_t kNativeStopAnimTask = 0x2BF15FF56800C95Eull;
constexpr uint64_t kNativeIsEntityPlayingAnim = 0x593B6EB7211B62A3ull;

constexpr const char* kSleepAnimDictMale = "ambient@scenarios@sit@chair@fallasleep@male_a@average@base";
constexpr const char* kSleepAnimDictFemale = "ambient@scenarios@sit@chair@fallasleep@female_a@average@base";
constexpr const char* kSleepAnimClip = "base";

constexpr uint32_t JoaatLowerHash(const char* s) {
    uint32_t h = 0;
    for (size_t i = 0; s[i] != '\0'; ++i) {
        char c = s[i];
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        h += static_cast<uint8_t>(c);
        h += (h << 10);
        h ^= (h >> 6);
    }
    h += (h << 3);
    h ^= (h >> 11);
    h += (h << 15);
    return h;
}

// ViceHook / GTA VI context prompt action hashes (verified in ViceHook luahost.cpp & spawn.cpp).
constexpr uint32_t kInputContextA = 0x5181713Du;  // A (Xbox) / Cross (PS) / E (KB)
constexpr uint32_t kInputContextB = 0x3B24C470u;  // B (Xbox) / Circle (PS) / Back

float DistSq3(const Vec3& a, const Vec3& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}

template <typename Fn>
Fn ResolveExport(HMODULE vh, const char* name) {
    if (!vh) return nullptr;
    return reinterpret_cast<Fn>(GetProcAddress(vh, name));
}

uint32_t WithAlpha(uint32_t rgb, float alpha01) {
    const float clamped = std::clamp(alpha01, 0.0f, 1.0f);
    const uint32_t a = static_cast<uint32_t>(std::lround(clamped * 255.0f)) & 0xFFu;
    return (rgb & 0xFFFFFF00u) | a;
}

// Premultiplied BGRA pixel helper (0xAARRGGBB as uint32_t, as required by ViceHook createTextureFromPixels).
uint32_t PremulBGRA(float r, float g, float b, float a) {
    const float ac = std::clamp(a, 0.0f, 1.0f);
    const uint32_t A = static_cast<uint32_t>(std::lround(ac * 255.0f));
    const uint32_t R = static_cast<uint32_t>(std::lround(std::clamp(r, 0.0f, 1.0f) * ac * 255.0f));
    const uint32_t G = static_cast<uint32_t>(std::lround(std::clamp(g, 0.0f, 1.0f) * ac * 255.0f));
    const uint32_t B = static_cast<uint32_t>(std::lround(std::clamp(b, 0.0f, 1.0f) * ac * 255.0f));
    return (A << 24) | (R << 16) | (G << 8) | B;
}

uint32_t BlendOver(uint32_t dst, float sr, float sg, float sb, float sa) {
    const float da = static_cast<float>((dst >> 24) & 0xFFu) / 255.0f;
    const float dr = static_cast<float>((dst >> 16) & 0xFFu) / 255.0f;
    const float dg = static_cast<float>((dst >> 8) & 0xFFu) / 255.0f;
    const float db = static_cast<float>(dst & 0xFFu) / 255.0f;

    const float sac = std::clamp(sa, 0.0f, 1.0f);
    const float inv = 1.0f - sac;
    const float outA = sac + da * inv;
    const float outR = sr * sac + dr * inv;
    const float outG = sg * sac + dg * inv;
    const float outB = sb * sac + db * inv;

    const uint32_t A = static_cast<uint32_t>(std::lround(std::clamp(outA, 0.0f, 1.0f) * 255.0f));
    const uint32_t R = static_cast<uint32_t>(std::lround(std::clamp(outR, 0.0f, 1.0f) * 255.0f));
    const uint32_t G = static_cast<uint32_t>(std::lround(std::clamp(outG, 0.0f, 1.0f) * 255.0f));
    const uint32_t B = static_cast<uint32_t>(std::lround(std::clamp(outB, 0.0f, 1.0f) * 255.0f));
    return (A << 24) | (R << 16) | (G << 8) | B;
}

float SmoothStep(float edge0, float edge1, float x) {
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float SdRoundedBox(float px, float py, float bx, float by, float r) {
    const float qx = std::fabs(px) - bx + r;
    const float qy = std::fabs(py) - by + r;
    const float ox = std::max(qx, 0.0f);
    const float oy = std::max(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}

float SdSegment(float px, float py, float ax, float ay, float bx, float by) {
    const float pax = px - ax;
    const float pay = py - ay;
    const float bax = bx - ax;
    const float bay = by - ay;
    const float denom = bax * bax + bay * bay;
    const float h = (denom > 1e-6f) ? std::clamp((pax * bax + pay * bay) / denom, 0.0f, 1.0f) : 0.0f;
    const float dx = pax - bax * h;
    const float dy = pay - bay * h;
    return std::sqrt(dx * dx + dy * dy);
}

float SdTriangle(float px, float py, float x0, float y0, float x1, float y1, float x2, float y2) {
    auto cross = [](float ax, float ay, float bx, float by) { return ax * by - ay * bx; };
    const float e0x = x1 - x0, e0y = y1 - y0;
    const float e1x = x2 - x1, e1y = y2 - y1;
    const float e2x = x0 - x2, e2y = y0 - y2;
    const float v0x = px - x0, v0y = py - y0;
    const float v1x = px - x1, v1y = py - y1;
    const float v2x = px - x2, v2y = py - y2;

    const float d0 = SdSegment(px, py, x0, y0, x1, y1);
    const float d1 = SdSegment(px, py, x1, y1, x2, y2);
    const float d2 = SdSegment(px, py, x2, y2, x0, y0);
    const float dist = std::min(d0, std::min(d1, d2));

    const float s = (cross(e0x, e0y, e1x, e1y) >= 0.0f) ? 1.0f : -1.0f;
    const bool inside =
        (s * cross(e0x, e0y, v0x, v0y) >= 0.0f) &&
        (s * cross(e1x, e1y, v1x, v1y) >= 0.0f) &&
        (s * cross(e2x, e2y, v2x, v2y) >= 0.0f);
    return inside ? -dist : dist;
}

std::vector<uint32_t> BuildClockPillPixels(int w, int h) {
    std::vector<uint32_t> px(static_cast<size_t>(w) * h, 0u);
    const float cx = w * 0.5f;
    const float cy = h * 0.5f;
    const float bx = cx - 2.0f;
    const float by = cy - 2.0f;
    const float radius = by;  // Full semicircle ends (true stadium pill).

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const float d = SdRoundedBox(x + 0.5f - cx, y + 0.5f - cy, bx, by, radius);
            const float fillCov = 1.0f - SmoothStep(-0.75f, 0.75f, d);
            if (fillCov <= 0.0f) continue;

            // Warm dark translucent charcoal matching GTA VI's native bed/rest time pill.
            uint32_t c = PremulBGRA(0.145f, 0.137f, 0.153f, 0.78f * fillCov);

            // Subtle 1.5px soft outer edge highlight.
            const float rim = (1.0f - SmoothStep(-1.8f, -0.4f, d)) * fillCov;
            const float border = std::max(0.0f, fillCov - rim);
            if (border > 0.0f) {
                c = BlendOver(c, 1.0f, 1.0f, 1.0f, 0.10f * border);
            }
            px[static_cast<size_t>(y) * w + x] = c;
        }
    }
    return px;
}

std::vector<uint32_t> BuildDpadUpDownPixels(int size) {
    std::vector<uint32_t> px(static_cast<size_t>(size) * size, 0u);
    const float c = size * 0.5f;
    const float scale = size / 64.0f;

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float nx = (x + 0.5f - c) / scale;
            const float ny = (y + 0.5f - c) / scale;

            // Cross silhouette: horizontal bar + vertical bar.
            const float dHoriz = SdRoundedBox(nx, ny, 24.5f, 8.2f, 3.2f);
            const float dVert = SdRoundedBox(nx, ny, 8.2f, 24.5f, 3.2f);
            const float dCross = std::min(dHoriz, dVert);

            uint32_t col = 0u;

            // Subtle dark outer outline around the whole D-Pad cross.
            const float outlineCov = 1.0f - SmoothStep(1.2f, 2.8f, dCross);
            if (outlineCov > 0.0f) {
                col = PremulBGRA(0.06f, 0.06f, 0.08f, 0.85f * outlineCov);
            }

            // Muted dark grey base for the inactive left/right arms & center.
            const float baseCov = 1.0f - SmoothStep(-0.7f, 0.7f, dCross);
            if (baseCov > 0.0f) {
                col = BlendOver(col, 0.42f, 0.43f, 0.46f, baseCov);
            }

            // Bright white highlighted TOP and BOTTOM arms (indicating D-Pad Up/Down).
            const float dTopArm = SdRoundedBox(nx, ny + 15.8f, 6.8f, 7.6f, 2.5f);
            const float dBotArm = SdRoundedBox(nx, ny - 15.8f, 6.8f, 7.6f, 2.5f);
            const float activeCov = 1.0f - SmoothStep(-0.7f, 0.7f, std::min(dTopArm, dBotArm));
            if (activeCov > 0.0f) {
                col = BlendOver(col, 0.97f, 0.97f, 0.98f, activeCov);
            }

            // Small dark center pivot circle for authentic D-Pad look.
            const float dCenter = std::sqrt(nx * nx + ny * ny) - 4.2f;
            const float centerCov = 1.0f - SmoothStep(-0.7f, 0.7f, dCenter);
            if (centerCov > 0.0f) {
                col = BlendOver(col, 0.20f, 0.21f, 0.24f, centerCov);
            }

            px[static_cast<size_t>(y) * size + x] = col;
        }
    }
    return px;
}

std::vector<uint32_t> BuildArrowsUpDownPixels(int size) {
    std::vector<uint32_t> px(static_cast<size_t>(size) * size, 0u);
    const float c = size * 0.5f;
    const float scale = size / 64.0f;

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float nx = (x + 0.5f - c) / scale;
            const float ny = (y + 0.5f - c) / scale;

            // White rounded keycap matching GTA VI's native Shift / R keyboard icons.
            const float dKey = SdRoundedBox(nx, ny, 25.0f, 25.0f, 7.5f);
            uint32_t col = 0u;

            const float shadowCov = 1.0f - SmoothStep(0.5f, 2.5f, dKey);
            if (shadowCov > 0.0f) {
                col = PremulBGRA(0.04f, 0.04f, 0.05f, 0.65f * shadowCov);
            }

            const float keyCov = 1.0f - SmoothStep(-0.75f, 0.75f, dKey);
            if (keyCov > 0.0f) {
                col = BlendOver(col, 0.96f, 0.96f, 0.97f, keyCov);
            }

            // Crisp dark Up and Down triangles inside the keycap.
            const float dUp = SdTriangle(nx, ny, 0.0f, -15.5f, -11.0f, -3.5f, 11.0f, -3.5f);
            const float dDown = SdTriangle(nx, ny, 0.0f, 15.5f, 11.0f, 3.5f, -11.0f, 3.5f);
            const float arrowCov = 1.0f - SmoothStep(-0.7f, 0.7f, std::min(dUp, dDown));
            if (arrowCov > 0.0f) {
                col = BlendOver(col, 0.09f, 0.10f, 0.12f, arrowCov);
            }

            px[static_cast<size_t>(y) * size + x] = col;
        }
    }
    return px;
}

}  // namespace

GameBridge::~GameBridge() {
    Shutdown();
}

void GameBridge::Initialize() {
    ResolveOptionalExports();
    ProbeNativeSupport();
    CreateUiTextures();
}

void GameBridge::Shutdown() {
    if (m_sleepAnimActive) {
        StopSeatedSleepAnim(GetPlayerPed());
    }
    HideRestPrompt();
    HideSleepDialogPrompts();
    ReleaseUiTextures();
}

void GameBridge::CreateUiTextures() {
    if (!m_createTextureFromPixels) return;

    if (m_texClockPill < 0) {
        const auto pill = BuildClockPillPixels(280, 80);
        m_texClockPill = m_createTextureFromPixels(pill.data(), 280, 80);
    }
    if (m_texDpadUpDown < 0) {
        const auto dpad = BuildDpadUpDownPixels(64);
        m_texDpadUpDown = m_createTextureFromPixels(dpad.data(), 64, 64);
    }
    if (m_texArrowsUpDown < 0) {
        const auto arrows = BuildArrowsUpDownPixels(64);
        m_texArrowsUpDown = m_createTextureFromPixels(arrows.data(), 64, 64);
    }
    const auto button = [this](int& texture, const wchar_t* name, bool key) {
        if (texture < 0) {
            texture = m_createTextureFromPixels(BuildButtonIcon(name, key).data(), kButtonIconPx, kButtonIconPx);
        }
    };
    button(m_texButtonA, L"A", false);
    button(m_texButtonB, L"B", false);
    button(m_texKeyConfirm, L"E", true);
    button(m_texKeyBack, L"Backspace", true);

    Logger::Instance().Info(
        "Procedural UI textures created: pill=%d, dpad=%d, arrows=%d",
        m_texClockPill,
        m_texDpadUpDown,
        m_texArrowsUpDown);
}

void GameBridge::ReleaseUiTextures() {
    if (m_releaseTexture) {
        if (m_texClockPill >= 0) m_releaseTexture(m_texClockPill);
        if (m_texDpadUpDown >= 0) m_releaseTexture(m_texDpadUpDown);
        if (m_texArrowsUpDown >= 0) m_releaseTexture(m_texArrowsUpDown);
        for (int* const texture : {&m_texButtonA, &m_texButtonB, &m_texKeyConfirm, &m_texKeyBack}) {
            if (*texture >= 0) m_releaseTexture(*texture);
            *texture = -1;
        }
    }
    m_texClockPill = -1;
    m_texDpadUpDown = -1;
    m_texArrowsUpDown = -1;
}

void GameBridge::ResolveOptionalExports() {
    HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
    m_worldGetAll = ResolveExport<WorldGetAllFn>(vh, "worldGetAll");
    m_hudPrompt = ResolveExport<HudPromptFn>(vh, "hudPrompt");
    m_hudPromptFor = ResolveExport<HudPromptForFn>(vh, "hudPromptFor");
    m_hudPromptPressed = ResolveExport<HudPromptPressedFn>(vh, "hudPromptPressed");
    m_hudPromptShown = ResolveExport<HudPromptShownFn>(vh, "hudPromptShown");
    m_hudPromptDelete = ResolveExport<HudPromptDeleteFn>(vh, "hudPromptDelete");
    m_hudNotice = ResolveExport<HudNoticeFn>(vh, "hudNotice");
    m_getHookFeature = ResolveExport<GetHookFeatureFn>(vh, "getHookFeature");
    m_getTextWidth = ResolveExport<GetTextWidthFn>(vh, "getTextWidth");
    m_getTextWidthFont = ResolveExport<GetTextWidthFontFn>(vh, "getTextWidthFont");
    m_drawTextFont = ResolveExport<DrawTextFontFn>(vh, "drawTextFont");
    m_createTextureFromPixels = ResolveExport<CreateTextureFromPixelsFn>(vh, "createTextureFromPixels");
    m_drawImage = ResolveExport<DrawImageFn>(vh, "drawImage");
    m_releaseTexture = ResolveExport<ReleaseTextureFn>(vh, "releaseTexture");
    m_getPadKind = ResolveExport<GetPadKindFn>(vh, "getPadKind");
    m_blockGameInput = ResolveExport<BlockGameInputFn>(vh, "blockGameInput");
    m_blockGameKey = ResolveExport<BlockGameKeyFn>(vh, "blockGameKey");

    auto featureSupported = [this](const char* name, bool fnPresent) -> bool {
        if (!fnPresent) return false;
        if (!m_getHookFeature) return true;
        return m_getHookFeature(name) == 1;
    };

    m_hasWorldGetAll = featureSupported("worldGetAll", m_worldGetAll != nullptr);
    m_hasHudPrompt = featureSupported("hudPrompt",
                                      m_hudPrompt != nullptr && m_hudPromptPressed != nullptr &&
                                          m_hudPromptShown != nullptr && m_hudPromptDelete != nullptr);
    m_hasHudPromptFor = m_hasHudPrompt && (m_hudPromptFor != nullptr);
    m_hasHudNotice = featureSupported("hudNotice", m_hudNotice != nullptr);

    const uint32_t vhVer = getHookVersion();
    Logger::Instance().Info(
        "ViceHook v%u.%u.%u initialized (worldGetAll=%d, hudPrompt=%d, hudPromptFor=%d, hudNotice=%d)",
        (vhVer >> 16) & 0xFFu,
        (vhVer >> 8) & 0xFFu,
        vhVer & 0xFFu,
        m_hasWorldGetAll ? 1 : 0,
        m_hasHudPrompt ? 1 : 0,
        m_hasHudPromptFor ? 1 : 0,
        m_hasHudNotice ? 1 : 0);
}

void GameBridge::ProbeNativeSupport() {
    m_hasGetOffsetFromEntity = nativeExists(kNativeGetOffsetFromEntityGivenWorld) != FALSE;
    m_hasMaxPassengers = nativeExists(kNativeGetMaxPassengers) != FALSE;
    m_hasNumDoors = nativeExists(kNativeGetNumDoors) != FALSE;
    m_hasSeatFree = nativeExists(kNativeIsSeatFree) != FALSE;
    m_hasDoorLockStatus = nativeExists(kNativeGetDoorLockStatus) != FALSE;
    m_hasGetCurrentLanguage = nativeExists(kNativeGetCurrentLanguage) != FALSE;
    m_hasPlayersLastVehicle = nativeExists(kNativeGetPlayersLastVehicle) != FALSE;
    m_hasPlayersLastVehicleB = nativeExists(kNativeGetPlayersLastVehicleB) != FALSE;
    m_hasGetBlipFromEntity = nativeExists(kNativeGetBlipFromEntity) != FALSE;
    m_hasDoesBlipExist = nativeExists(kNativeDoesBlipExist) != FALSE;
    m_hasIsMissionEntity = nativeExists(kNativeIsMissionEntity) != FALSE;
    m_hasTaskEnterVehicle = nativeExists(kNativeTaskEnterVehicle) != FALSE;
    m_hasTaskLeaveAnyVehicle = nativeExists(kNativeTaskLeaveAnyVehicle) != FALSE;
    m_hasTaskLeaveVehicle = nativeExists(kNativeTaskLeaveVehicle) != FALSE;
    m_hasIsSittingInVehicle = nativeExists(kNativeIsPedSittingInVehicle) != FALSE;
    m_hasAdvanceClockTo = nativeExists(kNativeAdvanceClockTimeTo) != FALSE;
    m_hasSetClockTime = nativeExists(kNativeSetClockTime) != FALSE;
    m_hasRestoreStamina = nativeExists(kNativeRestorePedStamina) != FALSE;
    m_hasStaminaMultipliers = nativeExists(kNativeSetStaminaDepletionMult) != FALSE &&
                              nativeExists(kNativeSetStaminaRechargeMult) != FALSE;
    m_hasGetStaminaRechargeMult = nativeExists(kNativeGetStaminaRechargeMult) != FALSE;
    m_hasSetHealthRechargeMult = nativeExists(kNativeSetHealthRechargeMult) != FALSE;
    m_hasSetWellRested = nativeExists(kNativeSetPlayerWellRested) != FALSE;
    m_hasSetPedRestedFlag = nativeExists(kNativeSetPedRestedFlag) != FALSE;
    m_hasPostSleepPedFlag = nativeExists(kNativePostSleepPedFlag) != FALSE;
    m_hasSetCharNeedFloat = nativeExists(kNativeSetCharNeedFloat) != FALSE;
    m_hasGetPlayerCharHash = nativeExists(kNativeGetPlayerCharHash) != FALSE;
    m_hasClearPedBlood = nativeExists(kNativeClearPedBloodDamage) != FALSE;
    m_hasClearPedStatusEffect = nativeExists(kNativeClearPedStatusEffect) != FALSE;
    m_hasApplyPedStatusEffect = nativeExists(kNativeApplyPedStatusEffect) != FALSE;
    m_hasSetPedBlackboardBool = nativeExists(kNativeSetPedBlackboardBool) != FALSE;
    m_hasChargeFocus = nativeExists(kNativeChargeSpecialAbility) != FALSE;
    m_hasClearFacialOverride = nativeExists(kNativeClearFacialIdleOverride) != FALSE;
    m_hasSetPedSweat = nativeExists(kNativeSetPedSweat) != FALSE;
    m_hasIsGameplayCamRendering = nativeExists(kNativeIsGameplayCamRendering) != FALSE;
    m_hasIsLoadingScreenActive = nativeExists(kNativeIsLoadingScreenActive) != FALSE;
    m_hasIsPedMale = nativeExists(kNativeIsPedMale) != FALSE;
    m_hasPhoneTask = nativeExists(kNativeIsPedRunningPhoneTask) != FALSE;
    m_hasPhoneInHand = nativeExists(kNativeGetPhoneModelForPed) != FALSE &&
                       nativeExists(kNativeGetEntityInRightHand) != FALSE &&
                       nativeExists(kNativeGetEntityInLeftHand) != FALSE;
    m_hasAnimDictNatives = nativeExists(kNativeRequestAnimDict) != FALSE && nativeExists(kNativeHasAnimDictLoaded) != FALSE;
    m_hasPlayScriptedAnim = nativeExists(kNativePlayEntityScriptedAnim) != FALSE;
    m_hasStopAnimTask = nativeExists(kNativeStopAnimTask) != FALSE;
    m_hasIsEntityPlayingAnim = nativeExists(kNativeIsEntityPlayingAnim) != FALSE;

    Logger::Instance().Info(
        "Native probe: offset=%d, maxPass=%d, doors=%d, seatFree=%d, lock=%d, lastVeh=%d/%d, blip=%d, lang=%d, "
        "enterVeh=%d, leaveVeh=%d, sitting=%d, advClock=%d, setClock=%d, stamina=%d, rested=%d/%d/%d, focus=%d, anim=%d/%d",
        m_hasGetOffsetFromEntity ? 1 : 0,
        m_hasMaxPassengers ? 1 : 0,
        m_hasNumDoors ? 1 : 0,
        m_hasSeatFree ? 1 : 0,
        m_hasDoorLockStatus ? 1 : 0,
        m_hasPlayersLastVehicle ? 1 : 0,
        m_hasPlayersLastVehicleB ? 1 : 0,
        m_hasGetBlipFromEntity ? 1 : 0,
        m_hasGetCurrentLanguage ? 1 : 0,
        m_hasTaskEnterVehicle ? 1 : 0,
        m_hasTaskLeaveVehicle ? 1 : 0,
        m_hasIsSittingInVehicle ? 1 : 0,
        m_hasAdvanceClockTo ? 1 : 0,
        m_hasSetClockTime ? 1 : 0,
        m_hasRestoreStamina ? 1 : 0,
        m_hasSetWellRested ? 1 : 0,
        m_hasSetPedRestedFlag ? 1 : 0,
        m_hasSetHealthRechargeMult ? 1 : 0,
        m_hasChargeFocus ? 1 : 0,
        m_hasAnimDictNatives ? 1 : 0,
        m_hasPlayScriptedAnim ? 1 : 0);
}

Ped GameBridge::GetPlayerPed() const {
    return PLAYER::PLAYER_PED_ID();
}

bool GameBridge::IsPlayerAlive(Ped ped) const {
    if (!ped.valid()) return false;
    if (!ENTITY::DOES_ENTITY_EXIST(ped)) return false;
    if (ENTITY::IS_ENTITY_DEAD(ped)) return false;
    if (PED::IS_PED_DEAD_OR_DYING(ped, FALSE)) return false;
    return true;
}

bool GameBridge::IsPlayerEligibleOnFoot(Ped ped) const {
    if (!IsPlayerAlive(ped)) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, FALSE, FALSE, FALSE)) return false;
    if (PED::IS_PED_GETTING_INTO_A_VEHICLE(ped)) return false;
    if (PED::IS_PED_RAGDOLL(ped)) return false;
    if (PED::IS_PED_SWIMMING(ped)) return false;
    if (ENTITY::IS_ENTITY_IN_WATER(ped)) return false;
    return true;
}

bool GameBridge::IsPhoneOut(Ped ped) const {
    if (m_hasPhoneTask && PED::IS_PED_RUNNING_MOBILE_PHONE_TASK(ped, FALSE) != FALSE) return true;
    if (!m_hasPhoneInHand) return false;
    const auto model = static_cast<uint32_t>(vh::invoke<uint64_t>(kNativeGetPhoneModelForPed, ped));
    if (model == 0) return false;
    for (const uint64_t hand : {kNativeGetEntityInRightHand, kNativeGetEntityInLeftHand}) {
        const Entity held = vh::invoke<Entity>(hand, ped);
        if (held.valid() && ENTITY::DOES_ENTITY_EXIST(held) &&
            static_cast<uint32_t>(ENTITY::GET_ENTITY_MODEL(held)) == model) {
            return true;
        }
    }
    return false;
}

bool GameBridge::IsPedInAnyVehicle(Ped ped) const {
    if (!ped.valid() || !ENTITY::DOES_ENTITY_EXIST(ped)) return false;
    return PED::IS_PED_IN_ANY_VEHICLE(ped, FALSE, FALSE, FALSE) != FALSE;
}

bool GameBridge::IsPedSittingInVehicle(Ped ped, Vehicle veh) const {
    if (!ped.valid() || !veh.valid()) return false;
    if (!ENTITY::DOES_ENTITY_EXIST(ped) || !ENTITY::DOES_ENTITY_EXIST(veh)) return false;
    if (m_hasIsSittingInVehicle) {
        if (PED::IS_PED_SITTING_IN_VEHICLE(ped, veh) != FALSE) {
            return true;
        }
    }
    return (PED::IS_PED_IN_ANY_VEHICLE(ped, FALSE, FALSE, FALSE) != FALSE) &&
           (PED::IS_PED_GETTING_INTO_A_VEHICLE(ped) == FALSE);
}

bool GameBridge::IsPedGettingIntoVehicle(Ped ped) const {
    if (!ped.valid() || !ENTITY::DOES_ENTITY_EXIST(ped)) return false;
    return PED::IS_PED_GETTING_INTO_A_VEHICLE(ped) != FALSE;
}

bool GameBridge::DoesEntityExist(Entity entity) const {
    return entity.valid() && ENTITY::DOES_ENTITY_EXIST(entity) != FALSE;
}

Vec3 GameBridge::GetEntityCoords(Entity entity) const {
    const Vector3 v = ENTITY::GET_ENTITY_COORDS(entity, FALSE);
    return Vec3{v.x, v.y, v.z};
}

uint64_t GameBridge::GetEntityModelKey(Entity entity) const {
    return vh::invoke<uint64_t>(kNativeGetEntityModel, entity);
}

float GameBridge::GetEntitySpeed(Entity entity) const {
    return ENTITY::GET_ENTITY_SPEED(entity);
}

Vec3 GameBridge::GetLocalOffsetFromWorldCoords(Entity entity, const Vec3& worldPos) const {
    const Vector3 in{worldPos.x, worldPos.y, worldPos.z, 0.0f};
    const Vector3 out = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(entity, in);
    return Vec3{out.x, out.y, out.z};
}

bool GameBridge::IsVehicleSeatFree(Vehicle veh, int seatIndex) const {
    if (!DoesEntityExist(veh)) return false;
    if (!m_hasSeatFree) return true;
    return VEHICLE::IS_VEHICLE_SEAT_FREE(veh, seatIndex) != FALSE;
}

int GameBridge::ChooseFreeRearSeat(const VehicleCandidate& candidate) const {
    // RAGE seat indices: -1 = driver, 0 = front passenger, 1 = rear left, 2 = rear right.
    const int preferred = candidate.isLeftSide ? 1 : 2;
    const int fallback = candidate.isLeftSide ? 2 : 1;

    if (IsVehicleSeatFree(candidate.handle, preferred)) {
        return preferred;
    }
    if (candidate.maxPassengers >= 3 && IsVehicleSeatFree(candidate.handle, fallback)) {
        return fallback;
    }
    // Some 3-seater vehicles only expose seat 1.
    if (preferred != 1 && IsVehicleSeatFree(candidate.handle, 1)) {
        return 1;
    }
    return -2;
}

void GameBridge::TaskEnterVehicleSeat(Ped ped, Vehicle veh, int seatIndex, int timeoutMs) const {
    if (!DoesEntityExist(ped) || !DoesEntityExist(veh)) return;
    if (m_hasTaskEnterVehicle) {
        // speed = 1.0f (walk), flags = 1 (ECF_RESUME_IF_INTERRUPTED / normal enter animation).
        TASK::TASK_ENTER_VEHICLE(ped, veh, timeoutMs, seatIndex, 1.0f, 1);
    } else {
        PED::SET_PED_INTO_VEHICLE(ped, veh, seatIndex);
    }
}

void GameBridge::TaskLeaveVehicle(Ped ped, Vehicle veh) const {
    if (!DoesEntityExist(ped)) return;
    if (m_hasTaskLeaveAnyVehicle) {
        // delayMs = 0, flags = 0: clean animated door-open exit.
        TASK::TASK_LEAVE_ANY_VEHICLE(ped, 0, 0);
    } else if (m_hasTaskLeaveVehicle && DoesEntityExist(veh)) {
        TASK::TASK_LEAVE_VEHICLE(ped, veh, 0, Entity{}, 0, 0);
    }
}

void GameBridge::ClearPedTasks(Ped ped) const {
    if (!DoesEntityExist(ped)) return;
    TASK::CLEAR_PED_TASKS(ped, TRUE, TRUE);
}

void GameBridge::PreloadSeatedSleepAnim(Ped ped) {
    if (!m_hasAnimDictNatives || !DoesEntityExist(ped)) return;
    const bool isMale = m_hasIsPedMale ? (PED::IS_PED_MALE(ped) != FALSE) : true;
    const uint32_t dictHash = JoaatLowerHash(isMale ? kSleepAnimDictMale : kSleepAnimDictFemale);
    STREAMING::REQUEST_ANIM_DICT(static_cast<int>(dictHash));
}

bool GameBridge::StartSeatedSleepAnim(Ped ped, bool upperBodyOnly) {
    if (!m_hasAnimDictNatives || !m_hasPlayScriptedAnim || !DoesEntityExist(ped)) {
        return false;
    }

    const bool isMale = m_hasIsPedMale ? (PED::IS_PED_MALE(ped) != FALSE) : true;
    const char* dictName = isMale ? kSleepAnimDictMale : kSleepAnimDictFemale;
    const uint32_t dictHash = JoaatLowerHash(dictName);
    const uint32_t clipHash = JoaatLowerHash(kSleepAnimClip);

    STREAMING::REQUEST_ANIM_DICT(static_cast<int>(dictHash));
    if (STREAMING::HAS_ANIM_DICT_LOADED(static_cast<int>(dictHash)) == FALSE) {
        return false;
    }

    // GTA VI PLAY_ENTITY_SCRIPTED_ANIM settings block (verified in ViceHook animations.cpp & luahost.cpp):
    // Reads from pointer + 8: dictHash (+0), clipHash (+4), weight (+12), rate (+16),
    // blendIn (+24), blendOut (+28), durationMs (+32), flags (+48), -1.0f (+72).
    // RAGE AF_* flags: 0x01 = AF_LOOPING, 0x10 = AF_UPPERBODY, 0x20 = AF_SECONDARY.
    // Do NOT call CLEAR_PED_TASKS here so the ped remains seated inside the vehicle.
    alignas(16) uint8_t block[0x100] = {};
    auto put = [&](int at, const void* v, size_t n) { std::memcpy(block + 8 + at, v, n); };

    const uint32_t ids[2] = {dictHash, clipHash};
    const float one = 1.0f;
    const float blendIn = 0.45f;
    const float blendOut = 0.65f;
    const float minusOne = -1.0f;
    const int32_t durationMs = -1;
    const uint64_t animFlag = upperBodyOnly ? 0x31ull : 0x21ull;  // AF_LOOPING | AF_SECONDARY [| AF_UPPERBODY]
    const uint64_t flags[3] = {animFlag, 1ull, 0x8000ull};

    put(0, ids, sizeof(ids));
    put(12, &one, sizeof(one));
    put(16, &one, sizeof(one));
    put(24, &blendIn, sizeof(blendIn));
    put(28, &blendOut, sizeof(blendOut));
    put(32, &durationMs, sizeof(durationMs));
    put(48, flags, sizeof(flags));
    put(72, &minusOne, sizeof(minusOne));

    TASK::PLAY_ENTITY_SCRIPTED_ANIM(ped, reinterpret_cast<Any>(block));

    m_activeSleepAnimDict = dictHash;
    m_activeSleepAnimClip = clipHash;
    m_sleepAnimActive = true;

    const bool playingNow = IsSeatedSleepAnimPlaying(ped);
    Logger::Instance().Info(
        "Started seated sleep anim (%s, clip=%s, flag=0x%llX, playingNow=%d)",
        isMale ? "male" : "female",
        kSleepAnimClip,
        static_cast<unsigned long long>(animFlag),
        playingNow ? 1 : 0);
    return true;
}

bool GameBridge::IsSeatedSleepAnimPlaying(Ped ped) const {
    if (!m_sleepAnimActive || !m_hasIsEntityPlayingAnim || !DoesEntityExist(ped)) {
        return false;
    }
    return ENTITY::IS_ENTITY_PLAYING_ANIM(
               ped,
               static_cast<int>(m_activeSleepAnimDict),
               static_cast<int>(m_activeSleepAnimClip),
               3) != FALSE;
}

void GameBridge::StopSeatedSleepAnim(Ped ped) {
    if (!m_sleepAnimActive) return;

    if (m_hasStopAnimTask && DoesEntityExist(ped)) {
        // Smooth blend-out back to the upright rear-seat idle posture.
        TASK::STOP_ANIM_TASK(
            ped,
            static_cast<int>(m_activeSleepAnimDict),
            static_cast<int>(m_activeSleepAnimClip),
            1.25f);
    }

    if (nativeExists(kNativeRemoveAnimDict) != FALSE && m_activeSleepAnimDict != 0) {
        STREAMING::REMOVE_ANIM_DICT(static_cast<int>(m_activeSleepAnimDict));
    }

    Logger::Instance().Info("Stopped seated sleep anim; ped returning to upright sitting posture.");
    m_sleepAnimActive = false;
    m_activeSleepAnimDict = 0;
    m_activeSleepAnimClip = 0;
}

uint32_t GameBridge::GetGameLanguageHash() const {
    if (!m_hasGetCurrentLanguage) return 0;
    return static_cast<uint32_t>(LOCALIZATION::GET_CURRENT_LANGUAGE());
}

GameClock GameBridge::GetGameClock() const {
    GameClock c{};
    c.hours = CLOCK::GET_CLOCK_HOURS();
    c.minutes = CLOCK::GET_CLOCK_MINUTES();
    c.seconds = CLOCK::GET_CLOCK_SECONDS();
    return c;
}

void GameBridge::AdvanceClockToHour(int targetHour, int targetMinute) const {
    const int h = ((targetHour % 24) + 24) % 24;
    const int m = ((targetMinute % 60) + 60) % 60;

    if (m_hasAdvanceClockTo) {
        CLOCK::ADVANCE_CLOCK_TIME_TO(h, m, 0);
    }
    if (m_hasSetClockTime) {
        if (CLOCK::GET_CLOCK_HOURS() != h || CLOCK::GET_CLOCK_MINUTES() != m) {
            CLOCK::SET_CLOCK_TIME(h, m, 0, FALSE);
        }
    }
}

int GameBridge::GetPlayerCharacterHash() const {
    if (!m_hasGetPlayerCharHash) return 0;
    return PLAYER::VI_GET_PLAYER_CHARACTER_HASH(PLAYER::GET_PLAYER_INDEX());
}

int GameBridge::GetPlayedLead() const {
    if (STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() != FALSE) return -1;
    switch (static_cast<uint32_t>(GetPlayerCharacterHash())) {
        case 0x072B3FF4u: return 0;
        case 0xD058819Fu: return 1;
        default: return -1;
    }
}

float GameBridge::RestoreRestedState(Ped ped) const {
    if (!IsPlayerAlive(ped)) return -1.0f;

    const int hpBefore = ENTITY::GET_ENTITY_HEALTH(ped);
    const int maxHp = ENTITY::GET_ENTITY_MAX_HEALTH(ped, FALSE);
    const float stamBefore = m_hasRestoreStamina ? PED::_GET_PED_STAMINA(ped) : -1.0f;
    const float maxStamBefore = m_hasRestoreStamina ? PED::_GET_PED_MAX_STAMINA(ped) : -1.0f;
    const float rechargeBefore = m_hasGetStaminaRechargeMult ? PED::_GET_STAMINA_RECHARGE_MULTIPLIER(ped) : -1.0f;

    // Mirror GTA VI's native safehouse bed wake-up sequence to clear immediate fatigue penalties:
    // restore recharge multipliers, clear character fatigue floats, and toggle the well-rested stamina boost.
    if (m_hasStaminaMultipliers) {
        PED::_SET_STAMINA_DEPLETION_MULTIPLIER(ped, 1.0f);
        PED::_SET_STAMINA_RECHARGE_MULTIPLIER(ped, 1.0f);
    }
    if (m_hasSetHealthRechargeMult) {
        PED::_SET_HEALTH_RECHARGE_MULTIPLIER(ped, 1.0f);
    }
    if (m_hasSetPedRestedFlag) {
        vh::invoke<void>(kNativeSetPedRestedFlag, ped, TRUE);
    }
    if (m_hasSetCharNeedFloat && m_hasGetPlayerCharHash) {
        const int charHash = GetPlayerCharacterHash();
        if (charHash != 0) {
            vh::invoke<void>(kNativeSetCharNeedFloat, charHash, static_cast<Hash>(kSleepCharNeedHashA), 0.0f);
            vh::invoke<void>(kNativeSetCharNeedFloat, charHash, static_cast<Hash>(kSleepCharNeedHashB), 0.0f);
        }
    }
    if (m_hasClearPedBlood) {
        PED::CLEAR_PED_BLOOD_DAMAGE(ped);
    }
    if (m_hasPostSleepPedFlag) {
        vh::invoke<void>(kNativePostSleepPedFlag, ped, TRUE);
    }
    if (m_hasSetWellRested) {
        vh::invoke<void>(kNativeSetPlayerWellRested, ped, TRUE, TRUE);
    }
    if (m_hasClearPedStatusEffect) {
        for (int effectHash : kSleepClearEffectHashes) {
            vh::invoke<void>(kNativeClearPedStatusEffect, ped, effectHash, Entity{});
        }
    }
    if (m_hasApplyPedStatusEffect) {
        vh::invoke<void>(kNativeApplyPedStatusEffect, ped, kSleepRestedEffectHash, Entity{});
    }
    if (m_hasSetPedBlackboardBool) {
        PED::_SET_PED_BLACKBOARD_BOOL(ped, kSleepBlackboardBoolA, FALSE, -1);
        PED::_SET_PED_BLACKBOARD_BOOL(ped, kSleepBlackboardBoolB, FALSE, -1);
    }

    if (maxHp > 0) {
        ENTITY::SET_ENTITY_HEALTH(ped, maxHp, Entity{}, FALSE, FALSE);
    }
    // Note: Do NOT call _RESET_PED_STAMINA here; it resets stamina modifiers (wiping the +25% well-rested boost)
    // and GTA VI's native bed sleep script never calls it. _RESTORE_PED_STAMINA refills to the current max.
    if (m_hasRestoreStamina) {
        PED::_RESTORE_PED_STAMINA(ped, 100.0f);
    }

    const float stamAfter = m_hasRestoreStamina ? PED::_GET_PED_STAMINA(ped) : -1.0f;
    const float maxStamAfter = m_hasRestoreStamina ? PED::_GET_PED_MAX_STAMINA(ped) : -1.0f;
    const float rechargeAfter = m_hasGetStaminaRechargeMult ? PED::_GET_STAMINA_RECHARGE_MULTIPLIER(ped) : -1.0f;

    const float focusBefore = m_hasChargeFocus ? PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(ped, 0) : -1.0f;
    if (m_hasChargeFocus) {
        PLAYER::VI_CHARGE_SPECIAL_ABILITY(ped, 0, 100.0f, TRUE, FALSE);
    }
    const float focusAfter = m_hasChargeFocus ? PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(ped, 0) : -1.0f;

    if (m_hasClearFacialOverride) {
        PED::CLEAR_FACIAL_IDLE_ANIM_OVERRIDE(ped);
    }
    if (m_hasSetPedSweat) {
        PED::SET_PED_SWEAT(ped, 0.0f);
    }

    Logger::Instance().Info(
        "Restored rested state: health %d -> %d/%d, stamina %.1f/%.1f -> %.1f/%.1f, "
        "recharge %.2f -> %.2f, focus %.1f -> %.1f",
        hpBefore,
        ENTITY::GET_ENTITY_HEALTH(ped),
        maxHp,
        stamBefore,
        maxStamBefore,
        stamAfter,
        maxStamAfter,
        rechargeBefore,
        rechargeAfter,
        focusBefore,
        focusAfter);

    return maxStamAfter;
}

bool GameBridge::ReassertRestedStateIfPenalized(Ped ped, float& expectedMaxStamina, bool forceReapply) const {
    if (!IsPlayerAlive(ped)) return false;

    const float maxStamNow = m_hasRestoreStamina ? PED::_GET_PED_MAX_STAMINA(ped) : -1.0f;
    const float rechargeNow = m_hasGetStaminaRechargeMult ? PED::_GET_STAMINA_RECHARGE_MULTIPLIER(ped) : 1.0f;

    const bool maxDropped = (expectedMaxStamina > 0.0f && maxStamNow > 0.0f && maxStamNow < expectedMaxStamina - 1.0f);
    const bool rechargeDropped = (m_hasGetStaminaRechargeMult && rechargeNow < 0.99f);
    if (!forceReapply && !maxDropped && !rechargeDropped) {
        return false;
    }

    if (m_hasStaminaMultipliers) {
        PED::_SET_STAMINA_DEPLETION_MULTIPLIER(ped, 1.0f);
        PED::_SET_STAMINA_RECHARGE_MULTIPLIER(ped, 1.0f);
    }
    if (m_hasSetHealthRechargeMult) {
        PED::_SET_HEALTH_RECHARGE_MULTIPLIER(ped, 1.0f);
    }
    if (m_hasSetPedRestedFlag) {
        vh::invoke<void>(kNativeSetPedRestedFlag, ped, TRUE);
    }
    if (m_hasSetCharNeedFloat && m_hasGetPlayerCharHash) {
        const int charHash = GetPlayerCharacterHash();
        if (charHash != 0) {
            vh::invoke<void>(kNativeSetCharNeedFloat, charHash, static_cast<Hash>(kSleepCharNeedHashA), 0.0f);
            vh::invoke<void>(kNativeSetCharNeedFloat, charHash, static_cast<Hash>(kSleepCharNeedHashB), 0.0f);
        }
    }
    if (m_hasPostSleepPedFlag) {
        vh::invoke<void>(kNativePostSleepPedFlag, ped, TRUE);
    }
    if (m_hasSetWellRested) {
        vh::invoke<void>(kNativeSetPlayerWellRested, ped, TRUE, TRUE);
    }
    if (m_hasClearPedStatusEffect) {
        for (int effectHash : kSleepClearEffectHashes) {
            vh::invoke<void>(kNativeClearPedStatusEffect, ped, effectHash, Entity{});
        }
    }
    if (m_hasApplyPedStatusEffect) {
        vh::invoke<void>(kNativeApplyPedStatusEffect, ped, kSleepRestedEffectHash, Entity{});
    }
    if (m_hasSetPedBlackboardBool) {
        PED::_SET_PED_BLACKBOARD_BOOL(ped, kSleepBlackboardBoolA, FALSE, -1);
        PED::_SET_PED_BLACKBOARD_BOOL(ped, kSleepBlackboardBoolB, FALSE, -1);
    }
    if (m_hasRestoreStamina) {
        PED::_RESTORE_PED_STAMINA(ped, 100.0f);
    }

    const float maxStamAfter = m_hasRestoreStamina ? PED::_GET_PED_MAX_STAMINA(ped) : -1.0f;
    const float rechargeAfter = m_hasGetStaminaRechargeMult ? PED::_GET_STAMINA_RECHARGE_MULTIPLIER(ped) : -1.0f;
    // Sync baseline to the post-assert cap so unrelated drops (e.g. hunger ticks) don't spam re-asserts.
    if (maxStamAfter > 0.0f) {
        expectedMaxStamina = maxStamAfter;
    }

    const bool actuallyRestored =
        (maxStamAfter > maxStamNow + 0.5f) || (rechargeAfter > rechargeNow + 0.01f);
    if (actuallyRestored) {
        Logger::Instance().Info(
            "Re-asserted rested state (%s): maxStamina %.1f -> %.1f, recharge %.2f -> %.2f",
            forceReapply ? "post-exit" : "fatigue-tick",
            maxStamNow,
            maxStamAfter,
            rechargeNow,
            rechargeAfter);
    }
    return actuallyRestored;
}

bool GameBridge::IsGamepadActive() const {
    if (!m_getPadKind) return false;
    return m_getPadKind() != 0;
}

bool GameBridge::IsGameplayHudVisible() const {
    if (m_hasIsLoadingScreenActive && DLC::GET_IS_LOADING_SCREEN_ACTIVE() != FALSE) {
        return false;
    }
    if (m_hasIsGameplayCamRendering && CAM::IS_GAMEPLAY_CAM_RENDERING() == FALSE) {
        return false;
    }
    return true;
}

void GameBridge::BlockSleepDialogInputs() const {
    if (m_blockGameInput) {
        // Keeps D-Pad (phone/HUD/radio) and A/B from triggering unrelated game actions while choosing sleep time.
        m_blockGameInput(VH_BLOCK_PAD_NAV);
    }
    if (m_blockGameKey) {
        m_blockGameKey(VK_UP);
        m_blockGameKey(VK_DOWN);
        m_blockGameKey(VK_RETURN);
        m_blockGameKey(VK_BACK);
        m_blockGameKey('E');
    }
}

void GameBridge::BlockAllMenuInputs() const {
    if (m_blockGameInput) {
        m_blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);
    }
}

bool GameBridge::EvaluateVehicleCandidate(
    Vehicle veh,
    const Vec3& playerPos,
    const RearZoneConfig& cfg,
    Vehicle lastVehA,
    Vehicle lastVehB,
    VehicleCandidate& out) const {
    if (!veh.valid() || !ENTITY::DOES_ENTITY_EXIST(veh)) return false;
    if (ENTITY::IS_ENTITY_DEAD(veh)) return false;
    if (ENTITY::IS_ENTITY_IN_WATER(veh)) return false;

    const Vec3 vehPos = GetEntityCoords(veh);
    const float maxScanSq = cfg.scanRadius * cfg.scanRadius;
    if (DistSq3(vehPos, playerPos) > maxScanSq) return false;

    const float speed = GetEntitySpeed(veh);
    if (speed > cfg.maxVehicleSpeedMps) return false;

    // Reject locked vehicles (RAGE eVehicleLockState: 0 = NONE, 1 = UNLOCKED; 2/3/4/7/8/10 = locked).
    int lockStatus = -1;
    if (m_hasDoorLockStatus) {
        lockStatus = VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS(veh);
        if (lockStatus != 0 && lockStatus != 1) {
            return false;
        }
    }

    // Reject vehicles with an active driver (don't climb into the back seat of a driven NPC car).
    if (m_hasSeatFree && VEHICLE::IS_VEHICLE_SEAT_FREE(veh, -1) == FALSE) {
        return false;
    }

    // Allow:
    // 1) Player's current last-used vehicle (matches GTA VI's grey stolen-vehicle map marker;
    //    automatically switches when the player drives another car), OR
    // 2) Registered / personal script-owned player vehicles (IS_ENTITY_A_MISSION_ENTITY == TRUE
    //    and unlocked, so owned vehicles work immediately even when arriving in another car), OR
    // 3) Any unlocked vehicle carrying an entity blip.
    const bool isLastVehicle =
        (lastVehA.valid() && veh == lastVehA) || (lastVehB.valid() && veh == lastVehB);
    const bool isMissionEntity = m_hasIsMissionEntity && (ENTITY::IS_ENTITY_A_MISSION_ENTITY(veh) != FALSE);
    int blipId = 0;
    bool hasVehicleBlip = false;
    if (m_hasGetBlipFromEntity) {
        blipId = HUD::GET_BLIP_FROM_ENTITY(veh, 0);
        if (blipId != 0) {
            hasVehicleBlip = m_hasDoesBlipExist ? (HUD::DOES_BLIP_EXIST(blipId) != FALSE) : true;
        }
    }

    if (!isLastVehicle && !isMissionEntity && !hasVehicleBlip) {
        return false;
    }

    int maxPassengers = 0;
    if (m_hasMaxPassengers) {
        maxPassengers = VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(veh);
        if (maxPassengers < cfg.minPassengers) {
            return false;
        }
    }

    int numDoors = -1;
    if (m_hasNumDoors) {
        numDoors = VEHICLE::GET_NUMBER_OF_VEHICLE_DOORS(veh);
        // RAGE door count includes hood + trunk (2-door coupes/pickups report 2-4, 4-door vehicles report 5-6).
        // Reject doorless vehicles (0) and 2-door vehicles without rear doors (< 5).
        if (numDoors < cfg.minDoors) {
            return false;
        }
    }

    if (!m_hasGetOffsetFromEntity) {
        return false;
    }

    // Transform player world position into vehicle-local coordinates:
    // +Y = front, -Y = rear, -X = left (driver side), +X = right (passenger side), +Z = up.
    const Vec3 local = GetLocalOffsetFromWorldCoords(veh, playerPos);
    const float absX = std::fabs(local.x);
    const float absZ = std::fabs(local.z);

    if (local.y < cfg.minLocalY || local.y > cfg.maxLocalY) return false;
    if (absX < cfg.minAbsLocalX || absX > cfg.maxAbsLocalX) return false;
    if (absZ > cfg.maxAbsLocalZ) return false;

    const bool isLeft = local.x < 0.0f;
    const Vec3 idealRearDoor{isLeft ? -1.35f : 1.35f, -0.85f, 0.0f};
    const float distToDoor = std::sqrt(DistSq3(local, idealRearDoor));

    bool rearSeatsFree = true;
    if (m_hasSeatFree) {
        const bool leftFree = VEHICLE::IS_VEHICLE_SEAT_FREE(veh, 1) != FALSE;
        const bool rightFree = (maxPassengers >= 3) ? (VEHICLE::IS_VEHICLE_SEAT_FREE(veh, 2) != FALSE) : true;
        rearSeatsFree = leftFree || rightFree;
    }

    out.handle = veh;
    out.modelKey = GetEntityModelKey(veh);
    out.vehiclePos = vehPos;
    out.playerLocalOffset = local;
    out.speedMps = speed;
    out.distanceToRearDoor = distToDoor;
    out.maxPassengers = maxPassengers;
    out.numDoors = numDoors;
    out.lockStatus = lockStatus;
    out.blipId = blipId;
    out.isLastVehicle = isLastVehicle;
    out.isMissionEntity = isMissionEntity;
    out.isLeftSide = isLeft;
    out.rearSeatsFree = rearSeatsFree;
    return true;
}

std::optional<VehicleCandidate> GameBridge::FindNearbyRearSeatVehicle(
    const Vec3& playerPos,
    const RearZoneConfig& cfg) const {
    std::optional<VehicleCandidate> best;

    const Vehicle lastVehA = m_hasPlayersLastVehicle ? PLAYER::GET_PLAYERS_LAST_VEHICLE() : Vehicle{};
    const Vehicle lastVehB = m_hasPlayersLastVehicleB ? PLAYER::VI_GET_PLAYERS_LAST_VEHICLE_B() : Vehicle{};

    if (m_hasWorldGetAll && m_worldGetAll) {
        constexpr int kMaxVehicles = 512;
        Entity vehicles[kMaxVehicles]{};
        const int count = m_worldGetAll(VH_WORLD_VEHICLES, vehicles, kMaxVehicles);
        const int limit = (count > kMaxVehicles) ? kMaxVehicles : count;

        for (int i = 0; i < limit; ++i) {
            VehicleCandidate cand{};
            if (EvaluateVehicleCandidate(vehicles[i], playerPos, cfg, lastVehA, lastVehB, cand)) {
                if (!best.has_value() || cand.distanceToRearDoor < best->distanceToRearDoor) {
                    best = cand;
                }
            }
        }
        return best;
    }

    // Safe fallback when worldGetAll() is unavailable (e.g. older VISE/ViceHook shims):
    // Do NOT call VEHICLE::GET_CLOSEST_VEHICLE with legacy GTA V flags, as it can null-dereference
    // inside GTA VI 1.0.2.1 on mission/special vehicles (read 0x650 at +0x4BEBB60).
    // Instead, directly evaluate the player's last-used vehicle handles.
    for (const Vehicle veh : {lastVehA, lastVehB}) {
        if (!veh.valid()) continue;
        if (best.has_value() && best->handle == veh) continue;
        VehicleCandidate cand{};
        if (EvaluateVehicleCandidate(veh, playerPos, cfg, lastVehA, lastVehB, cand)) {
            if (!best.has_value() || cand.distanceToRearDoor < best->distanceToRearDoor) {
                best = cand;
            }
        }
    }

    return best;
}

void GameBridge::ShowRestPrompt(const char* nativeLabel, const char* overlayLabel) {
    if (m_hasHudPrompt && !m_nativePromptFailedOnce) {
        const bool labelChanged = (m_activePromptLabel != nativeLabel);
        const bool stillShown = (m_nativePromptHandle != 0) && (m_hudPromptShown(m_nativePromptHandle) != FALSE);

        if (!stillShown || labelChanged) {
            HideRestPrompt();
            const int handle = m_hudPrompt(nativeLabel);
            if (handle != 0) {
                m_nativePromptHandle = handle;
                m_activePromptLabel = nativeLabel;
                return;
            }
            m_nativePromptFailedOnce = true;
            Logger::Instance().Warn("hudPrompt() returned 0; falling back to 2D overlay prompt.");
        } else {
            return;
        }
    }

    DrawOverlayPrompt(overlayLabel);
}

void GameBridge::HideRestPrompt() {
    if (m_nativePromptHandle != 0 && m_hudPromptDelete) {
        m_hudPromptDelete(m_nativePromptHandle);
    }
    m_nativePromptHandle = 0;
    m_activePromptLabel.clear();
}

bool GameBridge::PollNativePromptPressed() {
    if (m_nativePromptHandle == 0 || !m_hudPromptPressed) {
        return false;
    }
    return m_hudPromptPressed(m_nativePromptHandle) != FALSE;
}

// The game shows one prompt for each button, the one with the highest priority (1 to 4), whether or not the player can see
// what it is for. In the dialog A and B are the dialog's.
static void RaisePrompt(int handle) {
    static const bool known = nativeExists(0x2F2E9D7635DB0AD7ull) != FALSE;
    if (known) HUD::_UI_PROMPT_SET_PRIORITY(handle, 4);
}

void GameBridge::ShowSleepDialogPrompts(const char* sleepActionLabel, const char* backLabel) {
    if (!m_hasHudPromptFor || m_sleepDialogNativeFailed) {
        return;
    }

    const bool confirmAlive =
        (m_sleepConfirmPromptHandle != 0) && (m_hudPromptShown(m_sleepConfirmPromptHandle) != FALSE);
    const bool backAlive =
        (m_sleepBackPromptHandle != 0) && (m_hudPromptShown(m_sleepBackPromptHandle) != FALSE);

    if (!confirmAlive || m_activeSleepConfirmLabel != sleepActionLabel) {
        if (m_sleepConfirmPromptHandle != 0) {
            m_hudPromptDelete(m_sleepConfirmPromptHandle);
            m_sleepConfirmPromptHandle = 0;
        }
        const int h = m_hudPromptFor(sleepActionLabel, kInputContextA);
        if (h == 0) {
            m_sleepDialogNativeFailed = true;
            HideSleepDialogPrompts();
            Logger::Instance().Warn("hudPromptFor(INPUT_CONTEXT_A) failed; using 2D overlay sleep menu.");
            return;
        }
        m_sleepConfirmPromptHandle = h;
        RaisePrompt(h);
        m_activeSleepConfirmLabel = sleepActionLabel;
    }

    if (!backAlive || m_activeSleepBackLabel != backLabel) {
        if (m_sleepBackPromptHandle != 0) {
            m_hudPromptDelete(m_sleepBackPromptHandle);
            m_sleepBackPromptHandle = 0;
        }
        const int h = m_hudPromptFor(backLabel, kInputContextB);
        if (h != 0) {
            m_sleepBackPromptHandle = h;
            RaisePrompt(h);
            m_activeSleepBackLabel = backLabel;
        }
    }

    WatchPrompt("sleep", m_sleepConfirmPromptHandle, m_sleepConfirmSight);
    WatchPrompt("back", m_sleepBackPromptHandle, m_sleepBackSight);
}

void GameBridge::WatchPrompt(const char* which, int handle, HiddenFor& sight) {
    const int look = PromptSight::Look(handle);
    if (!sight.Add(look)) return;
    if (sight.Hidden()) {
        Logger::Instance().Warn("The game does not draw the '%s' prompt (its reason: 0x%X); the mod draws the row.", which,
                                static_cast<unsigned>(look));
        PromptSight::LogDrawn();
    } else {
        Logger::Instance().Info("The game draws the '%s' prompt again.", which);
    }
}

void GameBridge::HideSleepDialogPrompts() {
    if (m_sleepConfirmPromptHandle != 0 && m_hudPromptDelete) {
        m_hudPromptDelete(m_sleepConfirmPromptHandle);
    }
    if (m_sleepBackPromptHandle != 0 && m_hudPromptDelete) {
        m_hudPromptDelete(m_sleepBackPromptHandle);
    }
    m_sleepConfirmPromptHandle = 0;
    m_sleepBackPromptHandle = 0;
    m_activeSleepConfirmLabel.clear();
    m_activeSleepBackLabel.clear();
    m_sleepConfirmSight.Reset();
    m_sleepBackSight.Reset();
}

bool GameBridge::PollSleepConfirmPromptPressed() {
    if (m_sleepConfirmPromptHandle == 0 || !m_hudPromptPressed) {
        return false;
    }
    return m_hudPromptPressed(m_sleepConfirmPromptHandle) != FALSE;
}

bool GameBridge::PollSleepBackPromptPressed() {
    if (m_sleepBackPromptHandle == 0 || !m_hudPromptPressed) {
        return false;
    }
    return m_hudPromptPressed(m_sleepBackPromptHandle) != FALSE;
}

void GameBridge::DrawSleepDialogOverlay(
    const char* formattedClock,
    const char* alarmLabel,
    const char* sleepActionLabel,
    const char* backLabel,
    bool useGamepadIcons) const {
    const char* timeBuf = (formattedClock && *formattedClock) ? formattedClock : "00:00";

    // Anchored flush with GTA VI's native bottom-right prompt column (measured from live 16:9 captures).
    constexpr float kRightEdge = 0.980f;
    constexpr float kTimeSize = 0.022f;
    constexpr float kPillH = 0.037f;
    constexpr float kPillPadX = 0.015f;
    constexpr float kAlarmSize = 0.026f;
    static constexpr int kPromptFont = 2;  // Bahnschrift Bold Condensed (matches GTA VI's native prompt typeface)

    auto drawCondensedWithShadow = [this](const char* text, float x, float y, float size, uint32_t rgba, int align) {
        if (!text || !*text) return;
        if (m_drawTextFont) {
            m_drawTextFont(text, x + 0.0011f, y + 0.0018f, size, 0x000000B0u, align, kPromptFont);
            m_drawTextFont(text, x, y, size, rgba, align, kPromptFont);
        } else {
            drawText(text, x + 0.0011f, y + 0.0018f, size, 0x000000B0u, align);
            drawText(text, x, y, size, rgba, align);
        }
    };

    float timeW = 0.056f;
    if (m_getTextWidth) {
        const float measured = m_getTextWidth(timeBuf, kTimeSize);
        if (measured > 0.01f) {
            timeW = measured;
        }
    }

    // A prompt can be there without being on the screen: its row is drawn here then.
    const bool drawConfirm = m_sleepConfirmPromptHandle == 0 || m_sleepConfirmSight.Hidden();
    const bool drawBack = m_sleepBackPromptHandle == 0 || m_sleepBackSight.Hidden();

    // 1) True anti-aliased rounded stadium pill for the live in-game clock ("3:42 pm" / "15:42 Uhr").
    const float clockY = 0.778f;
    const float pillW = std::clamp(timeW + 2.0f * kPillPadX, 0.072f, 0.135f);
    const float pillX = kRightEdge - pillW;

    if (m_texClockPill >= 0 && m_drawImage) {
        m_drawImage(m_texClockPill, pillX, clockY, pillW, kPillH, 1.0f);
    } else {
        drawRect(pillX, clockY, pillW, kPillH, 0x242226C8u);
    }
    // Offset accounts for DirectWrite top ascent padding so the time glyphs sit dead-center vertically.
    drawText(timeBuf, pillX + pillW * 0.5f, clockY + 0.0032f, kTimeSize, 0xF5F7FAFFu, 1);

    // 2) Authentic GTA VI "ALARM" row (bold condensed uppercase text + crisp D-Pad or Arrow keycap icon, no box).
    // Right-anchored strictly to kRightEdge so alignment never drifts on any aspect ratio, resolution, or language.
    const float alarmCenterY = 0.854f;
    const float iconW = 0.0168f;
    const float iconHApprox = iconW * (16.0f / 9.0f);
    const float iconX = kRightEdge - iconW;
    const float iconY = alarmCenterY - iconHApprox * 0.5f;

    const int alarmIconTex = useGamepadIcons ? m_texDpadUpDown : m_texArrowsUpDown;
    if (alarmIconTex >= 0 && m_drawImage) {
        // h = 0.0f preserves exact 1:1 pixel aspect ratio across all monitor aspect ratios.
        m_drawImage(alarmIconTex, iconX, iconY, iconW, 0.0f, 1.0f);
    }
    drawCondensedWithShadow(
        alarmLabel ? alarmLabel : "ALARM",
        iconX - 0.007f,
        alarmCenterY - kAlarmSize * 0.52f,
        kAlarmSize,
        0xF8F9FAFFu,
        2);

    // 3) Rows the game does not draw, as it draws them (measured at 2560 x 1440). It puts a single prompt of its own on the
    // lower place.
    constexpr float kUpperRowY = 0.9125f;
    constexpr float kLowerRowY = 0.9605f;
    auto drawRow = [&](const char* text, float centerY, int icon, const char* name) {
        constexpr float kIconW = 0.01465f;
        constexpr float kTextRight = 0.9595f;
        constexpr float kSize = 0.0255f;
        char line[160];
        std::snprintf(line, sizeof(line), "%s", text ? text : "");
        float right = kTextRight;
        if (icon >= 0 && m_drawImage) {
            constexpr float w = kIconW / kButtonIconFill;
            m_drawImage(icon, kRightEdge - (kIconW + w) * 0.5f, centerY - w * (16.0f / 9.0f) * 0.5f, w, 0.0f, 1.0f);
        } else {
            std::snprintf(line, sizeof(line), "%s  [%s]", text ? text : "", name);
            right = kRightEdge;
        }
        const float top = centerY - kSize * 0.52f - 0.0036f;
        auto put = [&](float dx, float dy, uint32_t rgba) {
            if (m_drawTextFont) {
                m_drawTextFont(line, right + dx, top + dy, kSize, rgba, 2, kPromptFont);
            } else {
                drawText(line, right + dx, top + dy, kSize, rgba, 2);
            }
        };
        constexpr float x = 0.00078f, y = 0.00139f;  // two pixels
        constexpr float around[8][2] = {{-x, 0.0f},           {x, 0.0f},           {0.0f, -y},          {0.0f, y},
                                        {-0.7f * x, -0.7f * y}, {0.7f * x, -0.7f * y}, {-0.7f * x, 0.7f * y}, {0.7f * x, 0.7f * y}};
        for (const auto& at : around) put(at[0], at[1], 0x000000FFu);
        put(0.0f, 0.0f, 0xFFFFFFFFu);
    };
    if (drawConfirm) {
        drawRow(sleepActionLabel, kUpperRowY, useGamepadIcons ? m_texButtonA : m_texKeyConfirm, useGamepadIcons ? "A" : "E");
    }
    if (drawBack) {
        drawRow(backLabel, drawConfirm ? kLowerRowY : kUpperRowY, useGamepadIcons ? m_texButtonB : m_texKeyBack,
                useGamepadIcons ? "B" : "Backspace");
    }
}

void GameBridge::DrawSleepFadeOverlay(float alpha, const char* centerTitle, const char* centerSubtitle) const {
    const float clamped = std::clamp(alpha, 0.0f, 1.0f);
    if (clamped <= 0.001f) return;

    drawRect(0.0f, 0.0f, 1.0f, 1.0f, WithAlpha(0x05060800u, clamped));

    // Fade the centered sleep text in gently when the screen is mostly dark.
    if (clamped > 0.65f) {
        const float textAlpha = std::clamp((clamped - 0.65f) / 0.35f, 0.0f, 1.0f);
        if (centerTitle && *centerTitle) {
            drawText(centerTitle, 0.50f, 0.455f, 0.034f, WithAlpha(0xF5F7FA00u, textAlpha), 1);
        }
        if (centerSubtitle && *centerSubtitle) {
            drawText(centerSubtitle, 0.50f, 0.505f, 0.023f, WithAlpha(0xB8C4D000u, textAlpha), 1);
        }
    }
}

void GameBridge::DrawOverlayPrompt(const char* text) const {
    if (!text || !*text) return;

    constexpr float kTextSize = 0.022f;
    constexpr float kPadX = 0.014f;
    constexpr float kBoxH = 0.042f;
    constexpr float kAnchorX = 0.50f;
    constexpr float kBoxY = 0.855f;

    float textW = 0.18f;
    if (m_getTextWidth) {
        const float measured = m_getTextWidth(text, kTextSize);
        if (measured > 0.01f) {
            textW = measured;
        }
    }

    const float boxW = textW + 2.0f * kPadX;
    const float boxX = kAnchorX - boxW * 0.5f;

    drawRect(boxX, kBoxY, boxW, kBoxH, 0x0E1116D8u);
    drawRect(boxX, kBoxY, 0.0035f, kBoxH, 0x4FC3F7FFu);
    drawText(text, kAnchorX, kBoxY + 0.009f, kTextSize, 0xF5F7FAFFu, 1);
}

void GameBridge::ShowNotification(const char* text) const {
    if (!text || !*text) return;

    if (m_hasHudNotice && m_hudNotice) {
        if (m_hudNotice(VH_NOTICE_TOAST, text, 3.5f) != 0) {
            return;
        }
    }

    showNotification(text);
}

}  // namespace carsleep
