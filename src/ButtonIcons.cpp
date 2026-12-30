#include "ButtonIcons.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace carsleep {
namespace {

// How much of each pixel the name covers, 0 to 255, centered by its own ink. Empty if Windows cannot draw it.
std::vector<uint8_t> NameCoverage(const wchar_t* name, int size, int emPx, int maxWidth) {
    std::vector<uint8_t> out;
    const HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return out;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = size;
    info.bmiHeader.biHeight = -size;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    const HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap && bits) {
        const HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
        const int length = static_cast<int>(std::wcslen(name));
        for (int tries = 0; tries < 3; ++tries) {
            const HFONT font = CreateFontW(-emPx, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                                           CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Arial");
            if (!font) break;
            const HGDIOBJ oldFont = SelectObject(dc, font);
            SIZE extent{};
            GetTextExtentPoint32W(dc, name, length, &extent);
            const bool fits = extent.cx <= maxWidth;
            if (fits || tries == 2) {
                std::fill_n(static_cast<uint32_t*>(bits), static_cast<size_t>(size) * size, 0u);
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, RGB(255, 255, 255));
                TextOutW(dc, (size - extent.cx) / 2, (size - extent.cy) / 2, name, length);
                GdiFlush();
            }
            SelectObject(dc, oldFont);
            DeleteObject(font);
            if (fits) break;
            emPx = std::max(1, emPx * maxWidth / static_cast<int>(extent.cx));
        }
        const auto* const px = static_cast<const uint32_t*>(bits);
        int left = size, right = -1, top = size, bottom = -1;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                if ((px[y * size + x] & 0xFFu) < 64u) continue;
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
        if (right >= left) {
            const int dx = (size - 1 - left - right) / 2;
            const int dy = (size - 1 - top - bottom) / 2;
            out.assign(static_cast<size_t>(size) * size, 0u);
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    const int fromX = x - dx, fromY = y - dy;
                    if (fromX < 0 || fromY < 0 || fromX >= size || fromY >= size) continue;
                    out[static_cast<size_t>(y) * size + x] = static_cast<uint8_t>(px[fromY * size + fromX] & 0xFFu);
                }
            }
        }
        SelectObject(dc, oldBitmap);
    }
    if (bitmap) DeleteObject(bitmap);
    DeleteDC(dc);
    return out;
}

float Covered(float distance) { return std::clamp(0.5f - distance, 0.0f, 1.0f); }

}  // namespace

std::vector<uint32_t> BuildButtonIcon(const wchar_t* name, bool key) {
    constexpr int size = kButtonIconPx;
    constexpr float half = size * kButtonIconFill * 0.5f;
    constexpr float outline = 4.5f;
    const float corner = key ? 15.0f : half;
    const std::vector<uint8_t> letters = NameCoverage(name, size, 64, 88);

    std::vector<uint32_t> px(static_cast<size_t>(size) * size, 0u);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float qx = std::fabs(x + 0.5f - size * 0.5f) - half + corner;
            const float qy = std::fabs(y + 0.5f - size * 0.5f) - half + corner;
            const float d = std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - corner;
            const float alpha = Covered(d - outline);
            const float ink = letters.empty() ? 0.0f : letters[static_cast<size_t>(y) * size + x] / 255.0f;
            const float white = Covered(d) * (1.0f - ink);
            const auto a = static_cast<uint32_t>(std::lround(alpha * 255.0f));
            const auto c = static_cast<uint32_t>(std::lround(std::min(alpha, white) * 255.0f));
            px[static_cast<size_t>(y) * size + x] = (a << 24) | (c << 16) | (c << 8) | c;
        }
    }
    return px;
}

}  // namespace carsleep
