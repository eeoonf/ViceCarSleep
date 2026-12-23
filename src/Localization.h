#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace carsleep {

struct LocalizedStrings {
    const char* langCode;
    bool use12HourClock;
    const char* clockSuffix;  // e.g. " Uhr" in German, "" in most languages

    const char* restPromptNative;
    const char* restPromptOverlay;
    const char* backPrompt;
    const char* alarmLabel;
    const char* rearSeatOccupiedToast;

    // Indexed by 0=Morning (07:00), 1=Noon (12:00), 2=Evening (19:00), 3=Night (00:00)
    const char* optionNames[4];
    const char* sleepUntilPrompts[4];
    const char* sleepingTitles[4];

    // Format string receiving the formatted wake-up clock string (one %s placeholder).
    const char* restedToastFmt;
};

class Localization {
public:
    // Accepts GTA VI's LOCALIZATION::GET_CURRENT_LANGUAGE() return value (32-bit JOAAT hash of ISO code,
    // e.g. joaat("en") = 0x08659ED8, joaat("de") = 0x64CB58DA) as well as legacy RAGE enum indices 0..12.
    static const LocalizedStrings& Get(uint32_t rawGameLanguageHashOrId);
    static void FormatClock(const LocalizedStrings& loc, int hours, int minutes, char* out, std::size_t outSize);
};

}  // namespace carsleep
