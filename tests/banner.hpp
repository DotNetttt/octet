#pragma once
#include "library.hpp"
#include <algorithm>
#include <cstdlib>

namespace octet::test {

// Original 32x32 indexed sprite shared by the preview and NDS forwarder tests.
inline std::array<std::uint8_t, 0x23C0> sampleBanner() {
    std::array<std::uint8_t, 0x23C0> data{};
    auto word = [&](int p, int value) {
        data[p] = std::uint8_t(value);
        data[p + 1] = std::uint8_t(value >> 8);
    };
    word(0, 0x0103);
    const char* names[] = {"Nova Hop", "Nova bondit"};
    for (int l = 0; l < 2; ++l) {
        for (int i = 0; names[l][i]; ++i) word(0x340 + 256 * l + 2 * i, names[l][i]);
    }
    const unsigned colors[][8] = {
        {0, 0x282056, 0x463591, 0x16163A, 0x36E1D2, 0x1AA2CD, 0xFFFFFF, 0xFFCE54},
        {0, 0x282056, 0x463591, 0x16163A, 0x9EF8A3, 0x14BD97, 0xFFFFFF, 0xFFCE54}
    };
    for (int p = 0; p < 2; ++p) for (int i = 0; i < 8; ++i) {
        unsigned v = colors[p][i];
        word(0x2240 + p * 32 + i * 2, ((v >> 19) & 31) | ((v >> 6) & 992) | ((v << 7) & 31744));
    }
    for (int frame = 0; frame < 5; ++frame) {
        unsigned char pixels[32][32]{};
        auto rect = [&](int x, int y, int w, int h, int color) {
            for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i)
                if (i >= 0 && i < 32 && j >= 0 && j < 32) pixels[j][i] = color;
        };
        rect(0, 0, 32, 32, 1);
        rect(0, 22, 32, 10, 2);
        rect(0, 29, 32, 3, 1);
        rect(7 + frame, 26, 18 - 2 * frame, 2, 3);
        rect(3, 4, 1, 5, 6);
        rect(1, 6, 5, 1, 6);
        rect(27, 11, 2, 2, 7);
        rect(25, 4, 1, 1, 6);
        const int lift[] = {0, -1, 2, 5, 7};
        int y = 12 - lift[frame];
        rect(10, y + 11, 5, 3, 5);
        rect(18, y + 11, 5, 3, 5);
        rect(7, y + 2, 19, 9, 5);
        rect(9, y, 15, 13, 5);
        rect(7, y + 2, 19, 7, 4);
        rect(9, y, 15, 11, 4);
        rect(10, y + 3, 13, 6, 3);
        rect(13, y + (frame == 1 ? 6 : 4), 2, frame == 1 ? 1 : 4, 6);
        rect(19, y + (frame == 1 ? 6 : 4), 2, frame == 1 ? 1 : 4, 6);
        rect(15, y - 3, 2, 4, 4);
        rect(14, y - 4, 4, 3, 7);
        rect(4, y + 6 - frame, 3, 4, 6);
        rect(26, y + 6 - frame, 3, 4, 6);
        for (int j = 0; j < 32; ++j) for (int i = 0; i < 32; i += 2) {
            int offset = ((j / 8) * 4 + i / 8) * 32 + (j % 8) * 4 + (i % 8) / 2;
            data[0x1240 + 512 * frame + offset] = pixels[j][i] | (pixels[j][i + 1] << 4);
        }
    }
    std::copy_n(data.data() + 0x1240, 512, data.data() + 0x20);
    std::copy_n(data.data() + 0x2240, 32, data.data() + 0x220);
    constexpr int frames[] = {0, 0, 0, 1, 2, 3, 12, 12, 3, 2, 1, 0};
    for (unsigned i = 0; i < 12; ++i) word(0x2340 + i * 2, (frames[i] << 8) | 6);
    return data;
}

inline void animatedFixture(Title& title) {
    const auto data = sampleBanner();
    if (!decodeBanner(title, data.data(), data.size()) || !title.animation) std::abort();
}

} // namespace octet::test
