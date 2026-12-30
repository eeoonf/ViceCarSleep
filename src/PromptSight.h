#pragma once

#include <cstdint>

namespace carsleep {

// Whether the game draws a prompt. A prompt can exist (hudPromptShown() says so) and not be on the screen: the game
// picks what it shows anew every frame and notes for each other prompt why it was left out.
class PromptSight {
public:
    static constexpr int kUnknown = -1;  // another build of the game, or no such prompt
    static constexpr int kDrawn = 0;

    static void Init(void* gameBase);
    // Script thread only. kUnknown, kDrawn, or the game's own number for why it is hidden.
    static int Look(int handle);
    // Writes the prompts that the game has in use to the log.
    static void LogDrawn();
};

// Smooths the frames in which the game is just choosing: a prompt counts as hidden after about a fifth of a second.
class HiddenFor {
public:
    void Reset() { m_score = 0; m_hidden = false; }
    // Returns true when the answer has changed.
    bool Add(int look) {
        if (look == PromptSight::kUnknown) return false;
        if (look == PromptSight::kDrawn) {
            if (m_score > 0) --m_score;
        } else {
            if (m_score < kFull) ++m_score;
        }
        const bool before = m_hidden;
        if (m_score >= kFull) m_hidden = true;
        if (m_score == 0) m_hidden = false;
        return m_hidden != before;
    }
    bool Hidden() const { return m_hidden; }

private:
    static constexpr int kFull = 12;
    int m_score = 0;
    bool m_hidden = false;
};

}  // namespace carsleep
