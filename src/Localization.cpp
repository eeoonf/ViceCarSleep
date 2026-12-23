#include "Localization.h"

#include <cstdio>

namespace carsleep {

namespace {

// Zero-overhead compile-time table covering all 13 standard Rockstar / RAGE game languages.
constexpr LocalizedStrings kLanguages[] = {
    // 0: English
    {
        "en",
        true,
        "",
        "Rest / Sleep",
        "Press [E] to Rest",
        "Back",
        "ALARM",
        "Rear seat is occupied",
        {"Morning", "Noon", "Evening", "Night"},
        {"Sleep until Morning", "Sleep until Noon", "Sleep until Evening", "Sleep until Night"},
        {"Sleeping until Morning...", "Sleeping until Noon...", "Sleeping until Evening...", "Sleeping until Night..."},
        "Rested - it is now %s",
    },
    // 1: French
    {
        "fr",
        false,
        "",
        "Se reposer / Dormir",
        "Appuyez sur [E] pour dormir",
        "Retour",
        "RÉVEIL",
        "La banquette arrière est occupée",
        {"Matin", "Midi", "Soir", "Nuit"},
        {"Dormir jusqu'au matin", "Dormir jusqu'à midi", "Dormir jusqu'au soir", "Dormir jusqu'à la nuit"},
        {"Repos jusqu'au matin...", "Repos jusqu'à midi...", "Repos jusqu'au soir...", "Repos jusqu'à la nuit..."},
        "Reposé - il est maintenant %s",
    },
    // 2: German
    {
        "de",
        false,
        " Uhr",
        "Ausruhen / Schlafen",
        "Drücke [E] zum Ausruhen",
        "Zurück",
        "WECKER",
        "Rückbank ist besetzt",
        {"Morgens", "Mittags", "Abends", "Nachts"},
        {"Bis Morgens schlafen", "Bis Mittags schlafen", "Bis Abends schlafen", "Bis Nachts schlafen"},
        {"Du schläfst bis Morgens...", "Du schläfst bis Mittags...", "Du schläfst bis Abends...",
         "Du schläfst bis Nachts..."},
        "Ausgeruht – es ist jetzt %s",
    },
    // 3: Italian
    {
        "it",
        false,
        "",
        "Riposa / Dormi",
        "Premi [E] per dormire",
        "Indietro",
        "SVEGLIA",
        "Il sedile posteriore è occupato",
        {"Mattina", "Mezzogiorno", "Sera", "Notte"},
        {"Dormi fino a mattina", "Dormi fino a mezzogiorno", "Dormi fino a sera", "Dormi fino a notte"},
        {"Riposo fino a mattina...", "Riposo fino a mezzogiorno...", "Riposo fino a sera...",
         "Riposo fino a notte..."},
        "Riposato - adesso sono le %s",
    },
    // 4: Spanish (Spain)
    {
        "es",
        false,
        "",
        "Descansar / Dormir",
        "Pulsa [E] para dormir",
        "Volver",
        "ALARMA",
        "El asiento trasero está ocupado",
        {"Mañana", "Mediodía", "Tarde", "Noche"},
        {"Dormir hasta la mañana", "Dormir hasta el mediodía", "Dormir hasta la tarde", "Dormir hasta la noche"},
        {"Durmiendo hasta la mañana...", "Durmiendo hasta el mediodía...", "Durmiendo hasta la tarde...",
         "Durmiendo hasta la noche..."},
        "Descansado - ahora son las %s",
    },
    // 5: Portuguese (Brazil)
    {
        "pt-BR",
        false,
        "",
        "Descansar / Dormir",
        "Pressione [E] para dormir",
        "Voltar",
        "ALARME",
        "O banco traseiro está ocupado",
        {"Manhã", "Meio-dia", "Noite", "Madrugada"},
        {"Dormir até de manhã", "Dormir até meio-dia", "Dormir até a noite", "Dormir até a madrugada"},
        {"Dormindo até de manhã...", "Dormindo até meio-dia...", "Dormindo até a noite...",
         "Dormindo até a madrugada..."},
        "Descansado - agora são %s",
    },
    // 6: Polish
    {
        "pl",
        false,
        "",
        "Odpocznij / Śpij",
        "Naciśnij [E], aby odpocząć",
        "Wróć",
        "BUDZIK",
        "Tylna kanapa jest zajęta",
        {"Rano", "Południe", "Wieczór", "Noc"},
        {"Śpij do rana", "Śpij do południa", "Śpij do wieczora", "Śpij do nocy"},
        {"Spanie do rana...", "Spanie do południa...", "Spanie do wieczora...", "Spanie do nocy..."},
        "Wypoczęty - jest teraz %s",
    },
    // 7: Russian
    {
        "ru",
        false,
        "",
        "Отдохнуть / Поспать",
        "Нажмите [E], чтобы поспать",
        "Назад",
        "БУДИЛЬНИК",
        "Заднее сиденье занято",
        {"Утро", "День", "Вечер", "Ночь"},
        {"Спать до утра", "Спать до полудня", "Спать до вечера", "Спать до ночи"},
        {"Сон до утра...", "Сон до полудня...", "Сон до вечера...", "Сон до ночи..."},
        "Вы отдохнули — сейчас %s",
    },
    // 8: Korean
    {
        "ko",
        false,
        "",
        "휴식 / 잠자기",
        "[E] 키를 눌러 휴식",
        "뒤로",
        "알람",
        "뒷좌석이 사용 중입니다",
        {"아침", "정오", "저녁", "밤"},
        {"아침까지 자기", "정오까지 자기", "저녁까지 자기", "밤까지 자기"},
        {"아침까지 취침 중...", "정오까지 취침 중...", "저녁까지 취침 중...", "밤까지 취침 중..."},
        "휴식 완료 - 현재 시간 %s",
    },
    // 9: Traditional Chinese
    {
        "zh-TW",
        false,
        "",
        "休息 / 睡覺",
        "按 [E] 休息",
        "返回",
        "鬧鐘",
        "後座已被佔用",
        {"早晨", "中午", "傍晚", "午夜"},
        {"睡到早晨", "睡到中午", "睡到傍晚", "睡到午夜"},
        {"正在睡到早晨...", "正在睡到中午...", "正在睡到傍晚...", "正在睡到午夜..."},
        "精神已恢復 - 現在時間 %s",
    },
    // 10: Japanese
    {
        "ja",
        false,
        "",
        "休む / 眠る",
        "[E] で休む",
        "戻る",
        "アラーム",
        "後部座席が空いていません",
        {"朝", "昼", "夕方", "深夜"},
        {"朝まで眠る", "昼まで眠る", "夕方まで眠る", "深夜まで眠る"},
        {"朝まで睡眠中...", "昼まで睡眠中...", "夕方まで睡眠中...", "深夜まで睡眠中..."},
        "体力が回復しました - 現在 %s",
    },
    // 11: Spanish (Mexico / Latin America)
    {
        "es-MX",
        true,
        "",
        "Descansar / Dormir",
        "Presiona [E] para dormir",
        "Volver",
        "ALARMA",
        "El asiento trasero está ocupado",
        {"Mañana", "Mediodía", "Tarde", "Noche"},
        {"Dormir hasta la mañana", "Dormir hasta mediodía", "Dormir hasta la tarde", "Dormir hasta la noche"},
        {"Durmiendo hasta la mañana...", "Durmiendo hasta mediodía...", "Durmiendo hasta la tarde...",
         "Durmiendo hasta la noche..."},
        "Descansado - ahora son las %s",
    },
    // 12: Simplified Chinese
    {
        "zh-CN",
        false,
        "",
        "休息 / 睡觉",
        "按 [E] 休息",
        "返回",
        "闹钟",
        "后排座位已被占用",
        {"早晨", "中午", "傍晚", "午夜"},
        {"睡到早晨", "睡到中午", "睡到傍晚", "睡到午夜"},
        {"正在睡到早晨...", "正在睡到中午...", "正在睡到傍晚...", "正在睡到午夜..."},
        "休息完成 - 现在时间 %s",
    },
};

constexpr int kLanguageCount = static_cast<int>(sizeof(kLanguages) / sizeof(kLanguages[0]));

constexpr uint32_t JoaatLower(const char* s) {
    uint32_t h = 0;
    for (std::size_t i = 0; s[i] != '\0'; ++i) {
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

static_assert(JoaatLower("en") == 0x08659ED8u, "GTA VI 'en' hash mismatch");
static_assert(JoaatLower("de") == 0x64CB58DAu, "GTA VI 'de' hash mismatch");

struct LangHashEntry {
    uint32_t hash;
    int tableIndex;
};

constexpr LangHashEntry kLangHashMap[] = {
    // 0: English
    {JoaatLower("en"), 0},
    {JoaatLower("en-us"), 0},
    {JoaatLower("en_us"), 0},
    {JoaatLower("en-gb"), 0},
    {JoaatLower("en_gb"), 0},
    {JoaatLower("english"), 0},
    // 1: French
    {JoaatLower("fr"), 1},
    {JoaatLower("fr-fr"), 1},
    {JoaatLower("fr_fr"), 1},
    {JoaatLower("french"), 1},
    // 2: German
    {JoaatLower("de"), 2},
    {JoaatLower("de-de"), 2},
    {JoaatLower("de_de"), 2},
    {JoaatLower("german"), 2},
    // 3: Italian
    {JoaatLower("it"), 3},
    {JoaatLower("it-it"), 3},
    {JoaatLower("it_it"), 3},
    {JoaatLower("italian"), 3},
    // 4: Spanish (Spain)
    {JoaatLower("es"), 4},
    {JoaatLower("es-es"), 4},
    {JoaatLower("es_es"), 4},
    {JoaatLower("spanish"), 4},
    // 5: Portuguese (Brazil)
    {JoaatLower("pt"), 5},
    {JoaatLower("pt-br"), 5},
    {JoaatLower("pt_br"), 5},
    {JoaatLower("portuguese"), 5},
    // 6: Polish
    {JoaatLower("pl"), 6},
    {JoaatLower("pl-pl"), 6},
    {JoaatLower("pl_pl"), 6},
    {JoaatLower("polish"), 6},
    // 7: Russian
    {JoaatLower("ru"), 7},
    {JoaatLower("ru-ru"), 7},
    {JoaatLower("ru_ru"), 7},
    {JoaatLower("russian"), 7},
    // 8: Korean
    {JoaatLower("ko"), 8},
    {JoaatLower("ko-kr"), 8},
    {JoaatLower("ko_kr"), 8},
    {JoaatLower("korean"), 8},
    // 9: Traditional Chinese
    {JoaatLower("zh-tw"), 9},
    {JoaatLower("zh_tw"), 9},
    {JoaatLower("zh-hant"), 9},
    {JoaatLower("zht"), 9},
    {JoaatLower("cht"), 9},
    // 10: Japanese
    {JoaatLower("ja"), 10},
    {JoaatLower("jp"), 10},
    {JoaatLower("ja-jp"), 10},
    {JoaatLower("ja_jp"), 10},
    {JoaatLower("japanese"), 10},
    // 11: Spanish (Mexico / LatAm)
    {JoaatLower("es-mx"), 11},
    {JoaatLower("es_mx"), 11},
    {JoaatLower("es-419"), 11},
    {JoaatLower("mexican"), 11},
    // 12: Simplified Chinese
    {JoaatLower("zh"), 12},
    {JoaatLower("zh-cn"), 12},
    {JoaatLower("zh_cn"), 12},
    {JoaatLower("zh-hans"), 12},
    {JoaatLower("zhs"), 12},
    {JoaatLower("chs"), 12},
};

}  // namespace

const LocalizedStrings& Localization::Get(uint32_t rawGameLanguageHashOrId) {
    for (const auto& entry : kLangHashMap) {
        if (entry.hash == rawGameLanguageHashOrId) {
            return kLanguages[entry.tableIndex];
        }
    }
    if (rawGameLanguageHashOrId < static_cast<uint32_t>(kLanguageCount)) {
        return kLanguages[rawGameLanguageHashOrId];
    }
    return kLanguages[0];
}

void Localization::FormatClock(const LocalizedStrings& loc, int hours, int minutes, char* out, std::size_t outSize) {
    const int h = ((hours % 24) + 24) % 24;
    const int m = ((minutes % 60) + 60) % 60;

    if (loc.use12HourClock) {
        const bool pm = (h >= 12);
        int h12 = h % 12;
        if (h12 == 0) h12 = 12;
        std::snprintf(out, outSize, "%d:%02d %s", h12, m, pm ? "pm" : "am");
    } else {
        std::snprintf(out, outSize, "%02d:%02d%s", h, m, loc.clockSuffix ? loc.clockSuffix : "");
    }
}

}  // namespace carsleep
