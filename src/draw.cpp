#include "draw.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#ifdef __3DS__
#include <3ds.h>
#endif

extern "C" const std::uint8_t octet_font[];

namespace octet {
namespace {

struct Glyph {
    std::uint32_t offset;
    std::uint16_t advance; // 1/64 px
    std::int8_t left, top;
    std::uint8_t width, height;
    std::uint8_t padding[2];
};
static_assert(sizeof(Glyph) == 12);
constexpr int Size[] = {11, 12, 13, 14, 16, 18, 24};
constexpr int Baseline[] = {4, 4, 5, 5, 6, 6, 8};

std::uint32_t word(unsigned n) {
    std::uint32_t value;
    std::memcpy(&value, octet_font + 4 * n, 4);
    return value;
}

Glyph glyph(std::uint32_t cp, Font face) {
    if (cp == 0x2191 || cp == 0x2193) return {0, 11 * 64, 0, 0, 0, 0, {}};
    const unsigned count = word(0);
    unsigned lo = 0, hi = count;
    if (cp >= 32 && cp < 127) lo = cp - 32;
    else {
        while (lo < hi) {
            unsigned mid = (lo + hi) / 2;
            if (word(1 + mid) < cp) lo = mid + 1;
            else hi = mid;
        }
        if (lo == count || word(1 + lo) != cp) {
            if (cp >= 0x3000) return {0, std::uint16_t(Size[face] * 64), 0, 0, 0, 0, {}};
            lo = '?' - 32;
        }
    }
    Glyph value;
    const auto offset = 4 * (count + 1) + (unsigned(face) * count + lo) * sizeof(Glyph);
    std::memcpy(&value, octet_font + offset, sizeof(value));
    return value;
}

Pixel rgb(Color c) {
    return {std::uint8_t(c), std::uint8_t(c >> 8), std::uint8_t(c >> 16)};
}

unsigned coverage(int x, int y, int width, int height, int r) {
    if (!r) return 255;
    const int dx = r - std::min(x, width - x - 1);
    const int dy = r - std::min(y, height - y - 1);
    if (dx <= 0 || dy <= 0) return 255;
    // Signed distance to the nearest rounded corner, with a one-pixel transition.
    int d2 = (2 * dx - 1) * (2 * dx - 1) + (2 * dy - 1) * (2 * dy - 1);
    if (d2 >= (2 * r + 1) * (2 * r + 1)) return 0;
    if (d2 <= (2 * r - 1) * (2 * r - 1)) return 255;
    return unsigned(((2 * r + 1) * (2 * r + 1) - d2) * 255 / (8 * r));
}

#ifdef __3DS__
// Japanese and other full-width names use the console's shared font if present.
// No Nintendo font data is distributed with the executable.
bool drawShared(Canvas& canvas, int x, int y, int side, std::uint32_t cp, Color color) {
    static CFNT_s* font = R_SUCCEEDED(fontEnsureMapped()) ? fontGetSystemFont() : nullptr;
    if (!font || cp > 0xFFFF) return false;
    auto* info = fontGetGlyphInfo(font);
    if (!info || (info->sheetFmt != GPU_A4 && info->sheetFmt != GPU_A8) ||
        !info->nRows || !info->nLines || !info->cellHeight || !info->cellWidth) return false;
    const int index = fontGlyphIndexFromCodePoint(font, cp);
    const int perSheet = info->nRows * info->nLines;
    if (index < 0 || index / perSheet >= info->nSheets) return false;
    auto* texture = static_cast<u8*>(fontGetGlyphSheetTex(font, index / perSheet));
    if (!texture) return false;
    const int cellX = (index % info->nRows) * (info->cellWidth + 1) + 1;
    const int cellY = ((index % perSheet) / info->nRows) * (info->cellHeight + 1) + 1;
    if (cellX + info->cellWidth > info->sheetWidth || cellY + info->cellHeight > info->sheetHeight)
        return false;
    constexpr int spread[] = {0, 1, 4, 5, 16, 17, 20, 21};
    for (int j = 0; j < side; ++j) {
        for (int i = 0; i < side; ++i) {
            int sum = 0;
            for (int sample = 0; sample < 4; ++sample) {
                int px = cellX + ((4 * i + 1 + 2 * (sample % 2)) * info->cellWidth) / (4 * side);
                int py = cellY + ((4 * j + 1 + 2 * (sample / 2)) * info->cellHeight) / (4 * side);
                const unsigned pos = ((py / 8) * (info->sheetWidth / 8) + px / 8) * 64 +
                                     spread[px % 8] + 2 * spread[py % 8];
                const bool fourBit = info->sheetFmt == GPU_A4;
                if ((fourBit ? pos / 2 : pos) >= info->sheetSize) return false;
                sum += fourBit ? ((texture[pos / 2] >> ((pos % 2) * 4)) & 15) * 17 : texture[pos];
            }
            canvas.dot(x + i, y + j, color, sum / 4);
        }
    }
    return true;
}
#endif

} // namespace

int widthOf(const std::string& value, Font face) {
    unsigned width = 32;
    for (std::size_t i = 0; i < value.size();) width += glyph(nextCodepoint(value, i), face).advance;
    return int(width >> 6);
}

std::string fit(const std::string& value, Font face, int width) {
    if (widthOf(value, face) <= width) return value;
    int space = width - widthOf("…", face);
    if (space < 0) return {};
    int used = 32;
    std::size_t last = 0;
    for (std::size_t i = 0; i < value.size();) {
        used += glyph(nextCodepoint(value, i), face).advance;
        if ((used >> 6) > space) break;
        last = i;
    }
    return value.substr(0, last) + "…";
}

std::pair<std::string, std::string> wrap(const std::string& value, Font face, int width) {
    if (widthOf(value, face) <= width) return {value, {}};
    std::size_t last = 0, space = 0;
    int used = 32;
    for (std::size_t i = 0; i < value.size();) {
        if (value[i] == ' ') space = i;
        used += glyph(nextCodepoint(value, i), face).advance;
        if ((used >> 6) > width) break;
        last = i;
    }
    if (space && space >= last / 2) last = space;
    const auto start = value.find_first_not_of(' ', last);
    return {value.substr(0, last), start == std::string::npos ? "" : fit(value.substr(start), face, width)};
}

void Canvas::dot(int x, int y, Color color, unsigned alpha) {
    if (!alpha || unsigned(x) >= unsigned(w) || unsigned(y) >= unsigned(h)) return;
    auto& pixel = at(x, y);
    if (alpha == 255) pixel = rgb(color);
    else pixel = rgb(blend((pixel.r << 16) | (pixel.g << 8) | pixel.b, color, alpha));
}

void Canvas::rect(int x, int y, int width, int height, Color color) {
    auto pixel = rgb(color);
    const int top = std::max(y, 0), bottom = std::min(y + height, h);
    if (bottom <= top) return;
    for (int i = std::max(x, 0); i < std::min(x + width, w); ++i)
        std::fill_n(&at(i, bottom - 1), bottom - top, pixel);
}

void Canvas::round(int x, int y, int width, int height, int r, Color color) {
    if (width <= 0 || height <= 0) return;
    r = std::clamp(r, 0, std::min(width, height) / 2);
    rect(x + r, y, width - 2 * r, height, color);
    rect(x, y + r, r, height - 2 * r, color);
    rect(x + width - r, y + r, r, height - 2 * r, color);
    for (int i = 0; i < r; ++i) {
        for (int j = 0; j < r; ++j) {
            auto a = coverage(i, j, width, height, r);
            dot(x + i, y + j, color, a);
            dot(x + width - i - 1, y + j, color, a);
            dot(x + i, y + height - j - 1, color, a);
            dot(x + width - i - 1, y + height - j - 1, color, a);
        }
    }
}

void Canvas::circle(int x, int y, int radius, Color color) {
    round(x - radius, y - radius, 2 * radius, 2 * radius, radius, color);
}

void Canvas::line(int x0, int y0, int x1, int y1, Color color, int thickness) {
    const int dx = x1 - x0, dy = y1 - y0;
    const float inv = 1.f / std::max(dx * dx + dy * dy, 1);
    const int d = thickness / 2 + 1;
    for (int x = std::min(x0, x1) - d; x <= std::max(x0, x1) + d; ++x) {
        for (int y = std::min(y0, y1) - d; y <= std::max(y0, y1) + d; ++y) {
            float t = std::clamp(((x - x0) * dx + (y - y0) * dy) * inv, 0.f, 1.f);
            float rx = x - x0 - dx * t, ry = y - y0 - dy * t;
            float a = (thickness + 1) * 0.5f - std::sqrt(rx * rx + ry * ry);
            if (a > 0) dot(x, y, color, unsigned(std::min(a, 1.f) * 255));
        }
    }
}

void Canvas::gradient(int x, int y, int width, int height, Color start, Color end) {
    for (int j = 0; j < height; ++j)
        rect(x, y + j, width, 1, blend(start, end, j * 255 / std::max(1, height - 1)));
}

void Canvas::text(int x, int cy, const std::string& value, Font face, Color color,
                  Align align, int maxWidth) {
    const std::string shortened = maxWidth ? fit(value, face, maxWidth) : std::string{};
    const auto& s = maxWidth ? shortened : value;
    if (align == Center) x -= widthOf(s, face) / 2;
    if (align == EndAt) x -= widthOf(s, face);
    int advance = 32;
    for (std::size_t i = 0; i < s.size();) {
        auto cp = nextCodepoint(s, i);
        const auto g = glyph(cp, face);
        const int px = x + (advance >> 6);
        advance += g.advance;
        if (cp == 0x2191 || cp == 0x2193) {
            const int direction = cp == 0x2191 ? -1 : 1;
            line(px + 5, cy - 4, px + 5, cy + 4, color, 1);
            line(px + 2, cy + direction, px + 5, cy + 4 * direction, color, 1);
            line(px + 8, cy + direction, px + 5, cy + 4 * direction, color, 1);
            continue;
        }
        if (!g.offset) {
#ifdef __3DS__
            if (drawShared(*this, px, cy - Size[face] / 2, Size[face], cp, color)) continue;
#endif
            text(px, cy, "?", face, color);
            continue;
        }
        auto* alpha = octet_font + g.offset;
        for (int j = 0; j < g.height; ++j)
            for (int k = 0; k < g.width; ++k)
                dot(px + g.left + k, cy + Baseline[face] + g.top + j, color, *alpha++);
    }
}

void Canvas::icon(int x, int y, int side, const Icon& image, int radius) {
    for (int i = 0; i < side; ++i) {
        for (int j = 0; j < side; ++j) {
            const int sx = (2 * i + 1) * IconSide / (2 * side);
            const int sy = (2 * j + 1) * IconSide / (2 * side);
            const auto v = image.pixels[sy * IconSide + sx];
            const unsigned r = v >> 11, g = (v >> 5) & 63, b = v & 31;
            const Color c = ((r * 255 / 31) << 16) | ((g * 255 / 63) << 8) | (b * 255 / 31);
            dot(x + i, y + j, c, coverage(i, j, side, side, radius));
        }
    }
}

void Canvas::mark(int cx, int cy, int size) {
    // Three lozenges with an open centre on the top face.
    const Color layers[] = {0x427BFA, 0x14B9C9, 0x50F5D0};
    for (int layer = 0; layer < 3; ++layer) {
        int y = cy + (1 - layer) * (size * 2 / 9);
        for (int i = -size / 2; i < size / 2; ++i) {
            int half = size / 2 - std::abs(i);
            for (int j = -half / 2; j <= half / 2; ++j) {
                if (layer == 2 && std::abs(i) + 2 * std::abs(j) < size / 5)
                    dot(cx + i, y + j, 0x103246);
                else dot(cx + i, y + j, layers[layer]);
            }
        }
    }
}

} // namespace octet
