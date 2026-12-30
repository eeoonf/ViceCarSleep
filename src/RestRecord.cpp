#include "RestRecord.h"
#include "Logger.h"

#include <windows.h>
#include "main.h"

#include <algorithm>
#include <cstring>

namespace carsleep {
namespace {

constexpr uint32_t kCharacters[2] = {0x072B3FF4u, 0xD058819Fu};  // Jason, Lucia
constexpr uint32_t kScopes[2] = {0x25350E5Cu, 0xB3634B85u};

constexpr uintptr_t kArenaBaseRva = 0x0ABCE178;
constexpr uintptr_t kArenaSizeRva = 0x0ABCE1B0;
constexpr uintptr_t kMapTypeRva = 0x0ABC4750;
constexpr uintptr_t kMaxArena = 64u * 1024u * 1024u;

constexpr uint32_t kGameBuild = 1794606036u;  // Xbox Series 1.0.2.1
constexpr int32_t kSleepEvent = 8;
constexpr uint64_t kGiveUpMs = 60000;

struct MapHeader {
    uintptr_t type;
    uint32_t count, capacity;
    uintptr_t stride, flags, descriptor;
};
struct MapEntry {
    uint64_t bucket, key;
    uintptr_t owner;
};
struct Owner {
    uint8_t prefix[12];
    uint32_t character, index, scope;
    uint8_t other[56];
    uintptr_t physique;  // +0x50
    uint32_t hold;       // +0x58: not zero while the simulation is suspended
    uint32_t unknown;
    int32_t clock;       // +0x60: this character's time, in seconds
};
constexpr uintptr_t kCachedSleep = 0x78;  // The owner's copy of the last sleep (+0x7C the last meal)
static_assert(sizeof(MapHeader) == 40 && sizeof(MapEntry) == 24, "story VM map layout");
static_assert(offsetof(Owner, physique) == 0x50 && offsetof(Owner, clock) == 0x60, "story VM owner layout");

struct EventList {
    uintptr_t type, array;
    uint32_t count;
};
struct EventArray {
    uintptr_t type;
    uint32_t capacity, unused, stride;
    uint8_t rest[20];
};
struct Event {
    int32_t time, kind;
};
static_assert(sizeof(EventArray) == 0x28 && offsetof(EventArray, stride) == 0x10, "story VM array layout");

bool Copy(uintptr_t p, void* out, size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(p), out, n, &got) && got == n;
}

const char* NameOf(int who) { return who == 1 ? "Lucia" : "Jason"; }

}  // namespace

RestRecord::Arena RestRecord::CurrentArena() {
    const uintptr_t image = reinterpret_cast<uintptr_t>(getGameBase());
    uintptr_t base = 0, size = 0;
    if (!image || !Copy(image + kArenaBaseRva, &base, sizeof(base)) || !Copy(image + kArenaSizeRva, &size, sizeof(size)) ||
        !base || size < 4096 || size > kMaxArena || base > UINTPTR_MAX - size) {
        return {};
    }
    return {base, size, image + kMapTypeRva};
}

template <class T>
bool RestRecord::Load(uintptr_t p, T& out) const {
    return m_arena.Contains(p, sizeof(T)) && Copy(p, &out, sizeof(T));
}

bool RestRecord::HeaderAt(uintptr_t p, uint32_t& capacity) const {
    MapHeader h{};
    if (!Load(p, h) || h.type != m_arena.mapType || h.stride != sizeof(MapEntry) || h.count == 0 || h.count > h.capacity ||
        h.capacity > 256 || !m_arena.Contains(p, sizeof(h) + h.capacity * sizeof(MapEntry))) {
        return false;
    }
    capacity = h.capacity;
    return true;
}

bool RestRecord::Resolve(const Binding& b, int who, uintptr_t& owner, uintptr_t& physique) const {
    uint32_t capacity = 0, character = 0;
    MapEntry e{};
    Owner o{};
    if (!b.map || !HeaderAt(b.map, capacity) || b.slot >= capacity ||
        !Load(b.map + sizeof(MapHeader) + b.slot * sizeof(MapEntry), e) || e.key != kCharacters[who] || !Load(e.owner, o) ||
        o.character != kCharacters[who] || o.index != static_cast<uint32_t>(who) || o.scope != kScopes[who] ||
        !m_arena.Contains(o.physique, 0x78) || !Load(o.physique + 8, character) || character != kCharacters[who]) {
        return false;
    }
    owner = e.owner;
    physique = o.physique;
    return true;
}

void RestRecord::InspectMap(uintptr_t p, int who) {
    uint32_t capacity = 0;
    if (!HeaderAt(p, capacity)) return;
    for (uint32_t i = 0; i < capacity; ++i) {
        const Binding candidate{p, i};
        uintptr_t owner = 0, physique = 0;
        if (!Resolve(candidate, who, owner, physique)) continue;
        if (m_found.map && physique != m_foundPhysique) m_ambiguous = true;
        m_found = candidate;
        m_foundPhysique = physique;
    }
}

void RestRecord::Forget() {
    m_arena = {};
    m_bound = m_found = {};
    m_foundPhysique = 0;
    m_ambiguous = false;
    m_scanOffset = 0;
    m_retryAtMs = 0;
}

void RestRecord::Search(uint64_t nowMs, int who) {
    if (nowMs < m_retryAtMs) return;
    // One MiB a frame, so the search is never felt.
    static uintptr_t chunk[0x10000 / sizeof(uintptr_t)];
    for (int batch = 0; batch < 16 && m_scanOffset < m_arena.size; ++batch) {
        const size_t bytes = std::min<uintptr_t>(sizeof(chunk), m_arena.size - m_scanOffset);
        const uintptr_t start = m_arena.base + m_scanOffset;
        if (!Copy(start, chunk, bytes)) {
            Forget();
            m_retryAtMs = nowMs + 2000;
            return;
        }
        for (size_t i = 0; i < bytes / sizeof(uintptr_t); ++i) {
            if (chunk[i] == m_arena.mapType) InspectMap(start + i * sizeof(uintptr_t), who);
        }
        m_scanOffset += bytes;
    }
    if (m_scanOffset < m_arena.size) return;

    m_bound = m_ambiguous ? Binding{} : m_found;
    if (m_bound.map) {
        Logger::Instance().Info("Rest record of %s found.", NameOf(who));
    } else {
        Logger::Instance().Info("Rest record of %s %s; looking again in 3 s.", NameOf(who),
                                m_ambiguous ? "is there more than once" : "was not found");
    }
    m_found = {};
    m_foundPhysique = 0;
    m_ambiguous = false;
    m_scanOffset = 0;
    m_retryAtMs = nowMs + 3000;
}

RestRecord::View RestRecord::Read(int who, Rest& out) const {
    uintptr_t physique = 0;
    if (!Resolve(m_bound, who, out.owner, physique)) return View::Lost;

    Owner o{};
    if (!Load(out.owner, o) || !Load(out.owner + kCachedSleep, out.cached)) return View::Lost;
    if (o.hold != 0) return View::Held;
    out.clock = o.clock;
    if (out.clock <= 0) return View::Unknown;

    uintptr_t at = 0;
    EventList list{};
    EventArray array{};
    if (!Load(physique + 0x70, at) || !Load(at, list) || !list.type || !list.count || !Load(list.array, array) ||
        !array.type || array.stride != sizeof(Event) || array.capacity > 64 || list.count > array.capacity) {
        return View::Unknown;
    }
    out.slot = 0;
    for (uint32_t i = 0; i < list.count; ++i) {
        const uintptr_t item = list.array + sizeof(EventArray) + i * sizeof(Event);
        Event e{};
        if (!Load(item, e)) return View::Lost;
        if (e.kind != kSleepEvent) continue;
        if (out.slot) return View::Unknown;
        out.slot = item;
        out.slept = e.time;
    }
    return out.slot ? View::Ready : View::Unknown;
}

bool RestRecord::Write(int who, const Rest& seen, int32_t time) {
    // The whole way is walked again right before the write; the script fiber runs between the story VM's updates.
    Rest check{};
    if (!(CurrentArena() == m_arena) || Read(who, check) != View::Ready || check.slot != seen.slot || check.slept != seen.slept) {
        return false;
    }
    SIZE_T done = 0;
    return WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(check.slot), &time, sizeof(time), &done) &&
           done == sizeof(time);
}

void RestRecord::Prepare() { m_wanted = true; }
void RestRecord::Relax() { m_wanted = false; }

void RestRecord::Slept(uint64_t nowMs) {
    m_pending = true;
    m_sleptAtMs = nowMs;
    m_haveClock = false;
    m_lastView = View::Lost;
}

void RestRecord::Tick(uint64_t nowMs, int who, bool gameReady) {
    if (!m_wanted && !m_pending && !m_confirmAtMs) return;

    if (m_pending && nowMs - m_sleptAtMs > kGiveUpMs) {
        const char* why = m_lastView == View::Held      ? "the game holds the character's simulation (a mission?)"
                          : m_lastView == View::Unknown ? "the record does not look as expected"
                                                        : "the record was not found";
        Logger::Instance().Warn("Tiredness was not cleared: %s.", why);
        m_pending = false;
        return;
    }
    if (!gameReady || who < 0 || who > 1) return;

    if (!getGameBase() || getGameVersion() != kGameBuild) {
        if (m_pending) Logger::Instance().Warn("Tiredness was not cleared: game build %u is not known.", getGameVersion());
        m_wanted = m_pending = false;
        m_confirmAtMs = 0;
        return;
    }

    const Arena live = CurrentArena();
    if (!(live == m_arena) || who != m_who) {
        Forget();
        m_arena = live;
        m_who = who;
    }
    if (!m_arena.base) return;

    Rest rest{};
    const View view = Read(who, rest);
    if (view == View::Lost) {
        m_bound = {};
        Search(nowMs, who);
        return;
    }

    if (m_confirmAtMs) {
        if (nowMs < m_confirmAtMs) return;
        m_confirmAtMs = 0;
        Logger::Instance().Info("Rest record after sleeping: last sleep %d (the game's copy %d), now %d%s.", rest.slept, rest.cached,
                                rest.clock, rest.cached == m_written ? "; the game took it" : "");
        return;
    }
    if (!m_pending) return;
    m_lastView = view;
    if (view != View::Ready) return;

    // The character's clock follows the skipped hours on the scripts' next update: wait for that, but not for long.
    if (!m_haveClock) {
        m_haveClock = true;
        m_clockAtSleep = rest.clock;
    }
    if (rest.clock - m_clockAtSleep < 600 && nowMs - m_sleptAtMs < 1500) return;

    if (rest.slept >= rest.clock) {
        Logger::Instance().Info("%s is already rested (last sleep %d, now %d).", NameOf(who), rest.slept, rest.clock);
        m_pending = false;
        return;
    }
    if (!Write(who, rest, rest.clock)) return;  // Something moved: again on the next frame.
    const double hours = (static_cast<double>(rest.clock) - rest.slept) / 3600.0;
    Logger::Instance().Info("%s slept: last sleep %d -> %d (was %.1f game hours ago%s).", NameOf(who), rest.slept, rest.clock,
                            hours, hours >= 48.0 ? ", Tired" : "");
    m_written = rest.clock;
    m_pending = false;
    m_confirmAtMs = nowMs + 3000;
}

}  // namespace carsleep
