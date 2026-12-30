#pragma once

#include <cstddef>
#include <cstdint>

namespace carsleep {

// The game's own "last slept" time of the lead being played (game build 1.0.2.1).
//
// The game's scripts keep a list of {time, kind} events in the character's ScriptCharacterPhysique record. Kind 8 is the
// last sleep (kind 9 the last meal); the character becomes Tired once 48 game hours have passed since it. The scripts
// work the status out again on every update, so moving this one time forward is enough to be rested.
//
// The way to the record (story VM arena -> character map -> owner -> physique) and its checks are after Kerosene by
// ACDevkit and contributors (MIT License), src/training_data.cpp.
class RestRecord {
public:
    // Start looking for the record ahead of time (the sleep dialog opened).
    void Prepare();
    // The player slept: move the last sleep to the current game time as soon as that is safe.
    void Slept(uint64_t nowMs);
    // Once per frame. Does nothing unless prepared or something is pending.
    void Tick(uint64_t nowMs, int who, bool gameReady);
    // Stop looking unless a sleep is still waiting to be written.
    void Relax();

private:
    enum class View { Ready, Held, Lost, Unknown };
    struct Arena {
        uintptr_t base = 0, size = 0, mapType = 0;
        bool operator==(const Arena& o) const { return base == o.base && size == o.size && mapType == o.mapType; }
        bool Contains(uintptr_t p, size_t n) const { return p >= base && n <= size && p - base <= size - n; }
    };
    struct Binding {
        uintptr_t map = 0;
        uint32_t slot = 0;
    };
    struct Rest {
        uintptr_t owner = 0, slot = 0;
        int32_t clock = 0, slept = 0, cached = 0;
    };

    static Arena CurrentArena();
    template <class T>
    bool Load(uintptr_t p, T& out) const;
    bool HeaderAt(uintptr_t p, uint32_t& capacity) const;
    bool Resolve(const Binding& b, int who, uintptr_t& owner, uintptr_t& physique) const;
    void InspectMap(uintptr_t p, int who);
    void Search(uint64_t nowMs, int who);
    void Forget();
    View Read(int who, Rest& out) const;
    bool Write(int who, const Rest& seen, int32_t time);

    Arena m_arena{};
    int m_who = -1;
    Binding m_bound{}, m_found{};
    uintptr_t m_foundPhysique = 0;
    bool m_ambiguous = false;
    uintptr_t m_scanOffset = 0;
    uint64_t m_retryAtMs = 0;

    bool m_wanted = false;
    bool m_pending = false;
    bool m_haveClock = false;
    int32_t m_clockAtSleep = 0;
    uint64_t m_sleptAtMs = 0;
    uint64_t m_confirmAtMs = 0;
    int32_t m_written = 0;
    View m_lastView = View::Lost;
};

}  // namespace carsleep
