#pragma once

#include <cstdint>
#include <vector>

namespace carsleep {

constexpr int kButtonIconPx = 128;
constexpr float kButtonIconFill = 112.0f / 128.0f;  // the white part's share of the picture; its outline is around it

// A button as the game draws it in its prompts: a white disc (controller) or key cap (keyboard) with a black outline and
// its name in it. Premultiplied BGRA, kButtonIconPx square.
std::vector<uint32_t> BuildButtonIcon(const wchar_t* name, bool key);

}  // namespace carsleep
