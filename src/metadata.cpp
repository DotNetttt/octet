#include "library.hpp"
#include <algorithm>
#include <cstring>

namespace octet {
namespace {

std::uint16_t le16(const std::uint8_t* p) {
    return std::uint16_t(p[0]) | (std::uint16_t(p[1]) << 8);
}

void appendCodepoint(std::string& out, std::uint32_t c) {
    if (c < 0x80) out += char(c);
    else {
        if (c < 0x800) out += char(0xC0 | (c >> 6));
        else {
            if (c < 0x10000) out += char(0xE0 | (c >> 12));
            else {
                out += char(0xF0 | (c >> 18));
                out += char(0x80 | ((c >> 12) & 63));
            }
            out += char(0x80 | ((c >> 6) & 63));
        }
        out += char(0x80 | (c & 63));
    }
}

void readNames(Title& title, const std::uint8_t* data, int count,
               int stride, int units, bool banner) {
    auto read = [&](int slot) { return utf16Name(data + slot * stride, units, banner); };
    auto fr = read(2);
    auto en = read(1);
    if (fr.empty()) fr = en;
    for (int i = 0; i < count && fr.empty(); ++i) fr = read(i);
    title.name = std::move(fr);
    title.english = en != title.name ? std::move(en) : std::string{};
}

void readPalette(std::uint16_t* output, const std::uint8_t* input) {
    output[0] = 0xEF9E; // Neutral backing for transparent index zero.
    for (unsigned i = 1; i < 16; ++i) {
        const auto bgr = le16(input + 2 * i);
        const auto g = (bgr >> 5) & 31;
        output[i] = ((bgr & 31) << 11) | ((g * 2 + (g >> 4)) << 5) | ((bgr >> 10) & 31);
    }
}

bool drawDsIcon(Icon& icon, const std::uint8_t* tiles, const std::uint16_t* palette,
                bool flipX = false, bool flipY = false) {
    bool colored = false;
    for (int y = 0; y < 48; ++y) {
        const int sy = flipY ? 31 - y * 2 / 3 : y * 2 / 3;
        const int row = (sy / 8) * 128 + (sy % 8) * 4;
        for (int x = 0; x < 48; ++x) {
            const int sx = flipX ? 31 - x * 2 / 3 : x * 2 / 3;
            const int offset = row + (sx / 8) * 32 + (sx % 8) / 2;
            const auto index = (tiles[offset] >> ((sx & 1) * 4)) & 15;
            colored |= index != 0;
            icon.pixels[y * 48 + x] = palette[index];
        }
    }
    return colored;
}

std::shared_ptr<Animation> readAnimation(const std::uint8_t* data) {
    unsigned duration = 0, count = 0;
    for (; count < 64; ++count) {
        const auto token = le16(data + 0x2340 + count * 2);
        if (!token) break;
        if (!(token & 255)) return {}; // Malformed zero-duration token.
        duration += token & 255;
    }
    if (!duration || std::all_of(data + 0x1240, data + 0x2240,
                                 [](std::uint8_t b) { return !b; })) return {};
    auto a = std::make_shared<Animation>();
    a->duration = duration;
    std::copy_n(data + 0x1240, a->tiles.size(), a->tiles.begin());
    for (int p = 0; p < 8; ++p)
        readPalette(a->palettes.data() + p * 16, data + 0x2240 + p * 32);
    for (unsigned i = 0; i < count; ++i) a->steps[i] = le16(data + 0x2340 + i * 2);
    return a;
}

} // namespace

std::uint32_t nextCodepoint(const std::string& text, std::size_t& offset) {
    if (offset >= text.size()) return 0;
    auto first = std::uint8_t(text[offset++]);
    if (first < 0x80) return first;
    if (first < 0xC2 || first > 0xF4) return 0xFFFD;
    const unsigned n = first < 0xE0 ? 1 : (first < 0xF0 ? 2 : 3);
    std::uint32_t value = first & (0x3Fu >> n);
    for (unsigned i = 0; i < n; ++i) {
        if (offset >= text.size() || (text[offset] & 0xC0) != 0x80) return 0xFFFD;
        value = (value << 6) | (text[offset++] & 63);
    }
    if ((n == 2 && value < 0x800) || (n == 3 && value < 0x10000) ||
        (value >= 0xD800 && value <= 0xDFFF) || value > 0x10FFFF) return 0xFFFD;
    return value;
}

std::string utf16Name(const std::uint8_t* data, std::size_t units, bool banner) {
    std::string result;
    bool space = false;
    int lines = 0;
    for (std::size_t i = 0; i < units; ++i) {
        std::uint32_t cp = le16(data + 2 * i);
        if (cp == 0 || cp == 0xFFFF) break;
        // A three-line DS banner reserves its last line for the publisher.
        if (banner && cp == '\n' && ++lines == 2) break;
        if (cp <= 32 || (cp >= 0x7F && cp <= 0xA0) || cp == 0x3000) {
            space = !result.empty();
            continue;
        }
        if (cp == 0xFEFF || (cp >= 0x200B && cp <= 0x200F) ||
            (cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2066 && cp <= 0x2069)) continue;
        if (cp >= 0xD800 && cp <= 0xDFFF) {
            auto second = i + 1 < units ? le16(data + 2 * (i + 1)) : 0;
            if (cp < 0xDC00 && second >= 0xDC00 && second <= 0xDFFF) {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (second - 0xDC00);
                ++i;
            } else cp = 0xFFFD;
        }
        if (space) result += ' ';
        space = false;
        appendCodepoint(result, cp);
    }
    return result;
}

bool decodeSmdh(Title& title, const std::uint8_t* data, std::size_t length) {
    if (!data || length < 0x36C0 || std::memcmp(data, "SMDH", 4)) return false;
    readNames(title, data + 8, 16, 0x200, 64, false);
    if (title.name.empty()) readNames(title, data + 0x88, 16, 0x200, 128, false);
    title.animation.reset();
    title.icon.reset();

    // CTR icons are RGB565 in 8x8 tiles, in Morton order within each tile.
    constexpr int spread[] = {0, 1, 4, 5, 16, 17, 20, 21};
    auto icon = std::make_shared<Icon>();
    bool hasColor = false;
    for (int y = 0; y < 48; ++y) {
        for (int x = 0; x < 48; ++x) {
            const int tile = (y / 8) * 6 + x / 8;
            const int offset = tile * 64 + spread[x % 8] + 2 * spread[y % 8];
            auto pixel = le16(data + 0x24C0 + offset * 2);
            icon->pixels[y * 48 + x] = pixel;
            hasColor |= pixel != 0;
        }
    }
    if (hasColor) title.icon = std::move(icon);
    return true;
}

bool decodeBanner(Title& title, const std::uint8_t* data, std::size_t length) {
    if (!data || length < 0x840) return false;
    const int version = le16(data);
    if (version != 1 && version != 2 && version != 3 && version != 0x103) return false;
    int languages = version == 1 ? 6 : version == 2 ? 7 : 8;
    if (length < std::size_t(0x240 + languages * 0x100)) return false;
    readNames(title, data + 0x240, languages, 0x100, 128, true);
    title.animation.reset();
    title.icon.reset();
    auto icon = std::make_shared<Icon>();
    if (version == 0x103 && length >= 0x23C0) title.animation = readAnimation(data);
    if (title.animation) {
        title.animation->render(*icon, 0);
        title.icon = std::move(icon);
    } else {
        std::uint16_t palette[16];
        readPalette(palette, data + 0x220);
        if (drawDsIcon(*icon, data + 0x20, palette)) title.icon = std::move(icon);
    }
    return true;
}

bool Animation::render(Icon& icon, std::uint64_t timeMs) {
    if (!duration) return false;
    // Banner delays are ticks at 60 Hz. Absolute time avoids accumulating
    // rounding error or slowing down the sequence when a frame is skipped.
    unsigned tick = unsigned((timeMs * 60 / 1000) % duration);
    for (const auto token : steps) {
        const unsigned delay = token & 255;
        if (!delay) break;
        if (tick >= delay) { tick -= delay; continue; }
        const int frame = token >> 8;
        if (frame == lastFrame) return false;
        lastFrame = frame;
        drawDsIcon(icon, tiles.data() + (frame & 7) * 512,
                   palettes.data() + ((frame >> 3) & 7) * 16, frame & 64, frame & 128);
        return true;
    }
    return false;
}

} // namespace octet
