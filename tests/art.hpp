#pragma once

// Original miniature graphics for the synthetic catalogue. Never linked into Octet.
#include "draw.hpp"
#include "fixture.hpp"
#include <algorithm>
#include <cmath>

namespace octet::test {

inline std::shared_ptr<Icon> artwork(int variant) {
    std::array<Pixel, 48 * 48> pixels{};
    Canvas c(pixels.data(), 48, 48);
    const Color sky[] = {0x4089EB, 0xFEA343, 0x1C235B, 0x9DE383, 0x883FE4, 0x0C3356,
                         0x0E9DAB, 0x33244C, 0xE94A79, 0x75A5FF, 0xF9D158, 0x7252C9,
                         0x453359, 0x55CBD3, 0x16696C, 0x8B264C, 0xBCEDFF, 0x6853E9};
    const Color floor[] = {0x9FF5F0, 0xDC3532, 0xB44DD5, 0x3D9D4A, 0xF48CAE, 0x166998,
                           0x36E9C0, 0xF98863, 0xFEA87B, 0xD5FFFF, 0xF38F3E, 0xE98DCC,
                           0xF68353, 0x066ABA, 0x103044, 0xFF7175, 0x4288B2, 0x95BEFF};
    const Color white = 0xFFFAEE, dark = 0x142434;
    variant %= 18;
    c.gradient(0, 0, 48, 48, sky[variant], floor[variant]);
    auto stars = [&]() {
        for (int i = 0; i < 21; ++i) {
            const int x = (7 + i * 19) % 46, y = (3 + i * i * 13 + i) % 47;
            c.dot(x, y, white);
            if (i % 5 == 0) { c.rect(x - 1, y, 3, 1, white); c.rect(x, y - 1, 1, 3, white); }
        }
    };
    auto peak = [&](int x, int y, int rise, Color col, Color shadow) {
        for (int j = 0; j < rise; ++j) {
            c.rect(x - j, y + j, j, 1, j < 6 ? white : col);
            c.rect(x, y + j, j + 1, 1, j < 6 ? 0xCCE6EE : shadow);
        }
    };
    switch (variant) {
    case 0:
        c.circle(35, 12, 8, 0xFFF9B2);
        peak(7, 18, 30, 0x6E98CE, 0x435AAD);
        peak(26, 11, 37, 0x3976A8, 0x244380);
        c.circle(14, 58, 25, 0x60CF72); c.circle(39, 57, 27, 0x299D7D);
        c.line(5, 11, 9, 14, white, 1); c.line(9, 14, 13, 11, white, 1);
        c.line(13, 7, 15, 9, white, 1); c.line(15, 9, 18, 7, white, 1);
        break;
    case 1:
        for (int i = -10; i < 80; i += 12) c.line(i, 0, i - 34, 48, 0xFC6241, 5);
        c.round(6, 25, 9, 14, 2, dark); c.round(33, 25, 9, 14, 2, dark);
        c.round(10, 12, 28, 17, 7, white); c.round(13, 15, 22, 14, 4, dark);
        c.round(4, 22, 40, 13, 5, 0xFFCD2C); c.round(14, 28, 20, 6, 2, dark);
        c.circle(10, 27, 3, white); c.circle(38, 27, 3, white);
        break;
    case 2:
        stars();
        c.circle(24, 24, 13, 0xFB7B80);
        c.circle(22, 22, 11, 0xFFB163);
        c.line(4, 32, 44, 16, 0xF9E995, 4);
        c.line(6, 35, 45, 19, 0xFFFBE4, 1);
        c.circle(17, 17, 2, white);
        break;
    case 3:
        c.circle(24, 26, 16, 0xE95131); c.circle(23, 24, 14, 0xFF773B);
        c.round(20, 8, 14, 6, 3, 0x225639); c.circle(17, 18, 4, 0xFFC875);
        c.line(24, 12, 29, 6, 0x256737, 3);
        break;
    case 4:
        stars(); c.line(20, 15, 35, 11, white, 5); c.line(20, 15, 20, 31, white, 3);
        c.line(35, 11, 35, 26, white, 3); c.circle(16, 32, 6, white); c.circle(31, 28, 6, white);
        break;
    case 5:
        c.line(24, 8, 24, 19, white); c.circle(24, 8, 3, 0xFF695E);
        c.round(6, 14, 36, 24, 8, white); c.round(10, 18, 28, 14, 6, 0x18344D);
        c.round(16, 22, 4, 6, 2, 0x72FDF1); c.round(28, 22, 4, 6, 2, 0x72FDF1);
        c.rect(21, 34, 6, 1, 0x329898);
        break;
    case 6:
        for (int i = 0; i < 5; ++i) c.circle(8 + i * 10, 9 + (i * 13) % 31, 5, 0x4AF2C7);
        c.round(8, 8, 32, 32, 6, white);
        for (int x : {16, 32}) for (int y : {16, 32}) c.circle(x, y, 3, 0x187577);
        c.circle(24, 24, 3, 0x187577);
        break;
    case 7:
    case 12:
        stars(); c.circle(24, 26, 14, 0xFFE593);
        for (int j = 0; j < 24; j += 3) c.rect(2, 21 + j, 44, 1, 0xF6756B);
        for (int i = 0; i < 9; ++i) {
            int height = (7 * i + variant * 3) % 16;
            c.rect(i * 6, 36 - height, 7, 22 + height, dark);
            c.rect(i * 6 + 2, 39 - height, 2, 2, 0xFFCA65);
        }
        if (variant == 12) c.line(2, 3, 46, 45, white, 2);
        break;
    case 8:
        c.circle(16, 18, 9, white); c.circle(32, 18, 9, white);
        for (int j = 0; j < 19; ++j) c.rect(6 + j, 19 + j, 36 - 2 * j, 1, white);
        c.circle(17, 18, 3, 0xFFCEAD);
        break;
    case 9:
        c.circle(15, 15, 8, white); c.circle(36, 30, 7, white);
        c.line(8, 31, 39, 12, 0x263A7D, 5);
        c.line(22, 22, 10, 15, 0x2F5AAA, 4); c.line(22, 22, 23, 36, 0x2F5AAA, 4);
        c.line(8, 31, 6, 25, 0xE24548, 4);
        break;
    case 10:
        c.circle(24, 25, 17, 0x623453); c.circle(24, 24, 14, white);
        c.line(24, 24, 24, 13, 0xF24730, 3); c.line(24, 24, 32, 27, dark, 3);
        c.circle(24, 24, 3, 0x623453);
        break;
    case 11:
        stars(); c.line(8, 22, 24, 8, white, 3); c.line(24, 8, 40, 22, white, 3);
        c.round(13, 20, 22, 18, 4, white); c.rect(21, 27, 6, 11, 0x6B52C9);
        break;
    case 13:
        c.line(23, 10, 23, 34, dark, 2);
        for (int j = 0; j < 20; ++j) c.rect(25, 10 + j, j * 2 / 3 + 1, 1, white);
        for (int j = 0; j < 15; ++j) c.rect(20 - j * 2 / 3, 15 + j, j * 2 / 3 + 1, 1, 0xFFC956);
        c.line(8, 34, 39, 34, dark, 4); c.line(13, 37, 34, 37, dark, 3);
        break;
    case 14:
        stars();
        for (int i = 0; i < 3; ++i) {
            c.line(24, 10 + i * 8, 12, 24 + i * 8, 0x6EFDD5, 4);
            c.line(24, 10 + i * 8, 36, 24 + i * 8, 0x6EFDD5, 4);
        }
        break;
    case 15:
        for (int x : {15, 33}) for (int y : {15, 33}) c.round(x - 7, y - 7, 14, 14, 4, white);
        c.circle(33, 33, 7, dark);
        break;
    case 16:
        peak(19, 9, 40, 0x8CC4F7, 0x3764AA);
        peak(37, 19, 35, 0x5480CE, 0x2B466D);
        peak(7, 26, 30, 0x377BB9, 0x2E429A);
        break;
    case 17:
        stars(); c.circle(24, 24, 16, white); c.circle(31, 18, 14, 0x766CE3);
        c.circle(31, 18, 4, 0xFFD961);
        break;
    }
    auto icon = std::make_shared<Icon>();
    for (int y = 0; y < 48; ++y) for (int x = 0; x < 48; ++x) {
        auto p = c.at(x, y);
        icon->pixels[y * 48 + x] = ((p.r >> 3) << 11) | ((p.g >> 2) << 5) | (p.b >> 3);
    }
    return icon;
}

inline void samples(Fixture& f) {
    const char* names[] = {"Archipel céleste", "Turbo Rivals", "Orbite", "Le verger de Léo",
                           "Studio Mélodie", "Pocket Bots", "Six & Cie", "Nuit urbaine",
                           "Cœurs de papier", "Aéronautes", "Tempo", "Mini maison",
                           "Néon Express", "Cap à l’ouest", "La forêt des lucioles", "Quatuor",
                           "Hautes cimes", "Rêves lunaires"};
    const char* english[] = {"Sky Islands", "Turbo Rivals", "Orbit", "Leo’s Orchard",
                             "Melody Studio", "Pocket Bots", "Six & Co.", "City Lights",
                             "Paper Hearts", "Aviators", "Tempo", "Tiny House",
                             "Neon Express", "Due West", "Firefly Forest", "Quartet",
                             "High Peaks", "Lunar Dreams"};
    for (int i = 0; i < 18; ++i) {
        Id key = i == 6 ? Demo : Game + (i + 1) * 0x100;
        f.add(key, names[i], (2056 - i * 113ULL) << 20);
        f.records.back().icon = artwork(i);
        f.records.back().english = english[i];
    }
    f.add(0x0004000EDEAD0200ULL, "", 42ULL << 20);
    f.add(0x0004008CDEAD0300ULL, "", 33ULL << 20);
    f.add(0x000400100EC77800ULL, "Service de démonstration", 19ULL << 20, Medium::Nand);
    f.records.back().english = "Demo service";
    f.add(SystemDsi, "Réseau DS", 8ULL << 20, Medium::Nand);
    f.records.back().english = "DS network";
    for (int i = 0; i < 8; ++i) {
        f.add(Dsi + i * 256, names[17 - i], (21ULL - i * 2) << 20, Medium::Nand);
        f.records.back().icon = artwork(17 - i);
        f.records.back().english = english[17 - i];
    }
}

} // namespace octet::test
