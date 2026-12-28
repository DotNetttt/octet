#pragma once

#include "draw.hpp"

namespace octet::ui {

constexpr Color Text = 0xF5F9FF, Muted = 0xAFBED2, Dim = 0x91A4BA, Ink = 0x082836;
constexpr Color Mint = 0x56EBCD, Blue = 0x78BAFF, Red = 0xFF8186, Gold = 0xFFCA73;
constexpr Color Grape = 0xCDB4FF, Sky = 0x90CBFF, RedBg = 0x472934;

// All layers of both screens use the active tab's hue. Keep alert colors
// independent so warnings are recognizable even in the pink palette.
struct Theme {
    Color accent, bg, slot, bar, surface, line, highlight, pressed;

    constexpr Theme(Color tint, Color base)
        : accent(tint), bg(base), slot(blend(base, tint, 13)), bar(blend(base, tint, 21)),
          surface(blend(base, tint, 36)), line(blend(base, tint, 63)),
          highlight(blend(surface, tint, 22)), pressed(blend(bar, tint, 32)) {}
};

inline const Theme& theme(Palette palette, Tab tab) {
    static constexpr Theme themes[][2] = {
        {{Mint,     0x0B2225}, {Blue,     0x101E33}}, // Melon
        {{0xBBEF73, 0x172414}, {0x78EAB0, 0x0E241C}}, // Kiwi
        {{0xFFC25E, 0x2C1B12}, {0xFFE783, 0x28200E}}, // Mango
        {{0x77BAFF, 0x0E1B34}, {0x97DFFA, 0x0B2230}}, // Blueberry
        {{0xC2A0FF, 0x201534}, {0xE2B2FF, 0x291734}}, // Grape
        {{0xFFA0CE, 0x2C1424}, {0xF9B8E5, 0x2B172B}}, // Pitaya
    };
    static_assert(sizeof(themes) / sizeof(themes[0]) == unsigned(Palette::Count));
    return themes[unsigned(palette)][unsigned(tab)];
}
inline const Theme& theme(const App& app) { return theme(app.options.palette, app.tab); }
inline Color accent(const App& app) { return theme(app).accent; }

void caution(Canvas& c, int x, int y, int radius = 9);
void button(Canvas& c, int x, int y, int w, int h, Color fill, Color text,
            const std::string& key, const std::string& label);
void check(Canvas& c, int x, int y, Color color);
void lock(Canvas& c, int x, int y, Color color);
void glyphGear(Canvas& c, int x, int y, Color color, Color background);
void pageDisplay(Canvas& c, unsigned page, unsigned count, Color color);
void drawSettings(Canvas& c, const App& app);
void drawForwarder(Canvas& top, Canvas& bottom, const App& app);
void drawBatch(Canvas& top, Canvas& bottom, const App& app);

} // namespace octet::ui
