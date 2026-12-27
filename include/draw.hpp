#pragma once

#include "app.hpp"

namespace octet {

using Color = std::uint32_t;
enum Font { Tiny, Small, Body, Strong, Lead, Heading, Big };
enum Align { StartAt, Center, EndAt };

struct Pixel {
    std::uint8_t b, g, r;
};
static_assert(sizeof(Pixel) == 3);

int widthOf(const std::string& value, Font face);
std::string fit(const std::string& value, Font face, int width);
std::pair<std::string, std::string> wrap(const std::string& value, Font face, int width);
constexpr Color blend(Color from, Color to, unsigned alpha) {
    if (!alpha) return from;
    if (alpha >= 255) return to;
    const unsigned inv = 256 - alpha;
    const unsigned rb = ((from & 0xFF00FF) * inv + (to & 0xFF00FF) * alpha) >> 8;
    const unsigned g = ((from & 0x00FF00) * inv + (to & 0x00FF00) * alpha) >> 8;
    return (rb & 0xFF00FF) | (g & 0x00FF00);
}

// Same native, rotated BGR8 surface in the host renderer and on the 3DS.
class Canvas {
public:
    Canvas(Pixel* buffer, int width, int height = 240) : w(width), h(height), data(buffer) {}
    const int w, h;
    Pixel& at(int x, int y) const { return data[x * h + (h - 1 - y)]; }
    void dot(int x, int y, Color color, unsigned alpha = 255);
    void rect(int x, int y, int width, int height, Color color);
    void round(int x, int y, int width, int height, int radius, Color color);
    void circle(int x, int y, int radius, Color color);
    void line(int x0, int y0, int x1, int y1, Color color, int thickness = 2);
    void gradient(int x, int y, int width, int height, Color start, Color end);
    void text(int x, int centerY, const std::string& value, Font face, Color color,
              Align align = StartAt, int maxWidth = 0);
    void icon(int x, int y, int side, const Icon& image, int radius);
    void mark(int centerX, int centerY, int size);

private:
    Pixel* data;
};

void render(Canvas& top, Canvas& bottom, const App& app);
void splash(Canvas& top, Canvas& bottom, const App& app);

} // namespace octet
