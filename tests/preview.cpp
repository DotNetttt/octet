#include "art.hpp"
#include "banner.hpp"
#include "ui.hpp"
#include <cstdio>
#include <cstdlib>

using namespace octet;
using namespace octet::test;

static void save(const char* name, Canvas& c) {
    auto path = std::string("build/") + name + ".rgb";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) std::abort();
    for (int y = 0; y < c.h; ++y) for (int x = 0; x < c.w; ++x) {
        const auto p = c.at(x, y);
        std::fputc(p.r, f); std::fputc(p.g, f); std::fputc(p.b, f);
    }
    std::fclose(f);
}

static void preview(const char* name, const App& app) {
    std::vector<Pixel> buffer(400 * 492);
    Canvas out(buffer.data(), 400, 492);
    std::vector<Pixel> a(400 * 240), b(320 * 240);
    Canvas top(a.data(), 400), bottom(b.data(), 320);
    render(top, bottom, app);
    const auto& theme = ui::theme(app);
    const auto rgb = [](Pixel p) -> Color { return (p.r << 16) | (p.g << 8) | p.b; };
    // These margins are unobstructed in all modes. The splash gradient
    // ends in the same color as the lower screen.
    if (rgb(top.at(0, app.mode == Mode::Scan ? 239 : 100)) != theme.bg ||
        rgb(bottom.at(0, 125)) != theme.bg ||
        (app.mode == Mode::Settings &&
         (rgb(top.at(0, 0)) != theme.bar || rgb(bottom.at(0, 0)) != theme.bar))) {
        std::fprintf(stderr, "%s: unexpected screen colors\n", name);
        std::abort();
    }
    out.rect(0, 0, out.w, out.h, 0x070E18);
    for (int y = 0; y < 240; ++y) {
        for (int x = 0; x < 400; ++x) out.at(x, y) = top.at(x, y);
        for (int x = 0; x < 320; ++x) out.at(x + 40, y + 252) = bottom.at(x, y);
    }
    save(name, out);
}

int main() {
    std::array<Pixel, 48 * 48> pixels{};
    Canvas icon(pixels.data(), 48, 48);
    icon.gradient(0, 0, 48, 48, 0x263F5F, 0x0F1827);
    icon.mark(24, 24, 36);
    save("icon", icon);
    std::vector<Pixel> wide(256 * 128);
    Canvas banner(wide.data(), 256, 128);
    banner.gradient(0, 0, 256, 128, 0x213650, 0x101925);
    for (int i = 0; i < 10; ++i) {
        banner.line(i * 16 - 71, 0, i * 16 - 113, 42, 0x29425B, 2);
        banner.line(215 + i * 16, 86, 173 + i * 16, 128, 0x1C3349, 2);
    }
    banner.mark(81, 52, 43);
    banner.text(114, 51, "Octet", Big, 0xF5F9FF);
    banner.text(128, 90, "Nintendo 3DS   ·   DSiWare", Strong, 0x56EBCD, Center);
    save("banner", banner);
    Fixture f;
    App app(f);
    preview("boot", app);
    scan(app);
    preview("empty", app);
    samples(f);
    scan(app);
    preview("browse", app);
    press(app, A);
    press(app, Right);
    press(app, Right);
    press(app, A);
    press(app, Right);
    press(app, Down);
    press(app, A);
    press(app, Up);
    preview("grid", app);
    press(app, Select);
    press(app, A);
    finish(app);
    press(app, Down);
    press(app, Down);
    press(app, Down);
    press(app, Down);
    preview("settings", app);
    touch(app, 31, 67);
    press(app, B);
    preview("list", app);
    press(app, X);
    hold(app, 760);
    preview("review", app);
    press(app, B);
    press(app, R);
    press(app, Down);
    press(app, Down);
    preview("dsi", app);
    press(app, A);
    press(app, Up);
    press(app, A);
    press(app, X);
    hold(app);
    preview("deleting", app);
    app.removeNext();
    f.deleteError = 0xD8A08004;
    app.removeNext();
    finish(app);
    preview("report", app);
    press(app, A);
    press(app, Up);
    press(app, Up);
    preview("locked", app);
    f.listErrors[0] = 0xD8E007F7;
    scan(app);
    press(app, L);
    preview("error", app);

    Fixture sample;
    samples(sample);
    for (auto& t : sample.records)
        if (t.stamp.key.id == Dsi) animatedFixture(t);
    App gridEn(sample, {false, Layout::Grid, Order::Biggest, Language::English, Palette::Melon});
    scan(gridEn);
    for (unsigned key : {A, Right, Right, A, Right, Down, A, Up}) press(gridEn, key);
    preview("grid-en", gridEn);
    press(gridEn, X);
    hold(gridEn, 760);
    preview("review-en", gridEn);
    press(gridEn, B);
    press(gridEn, Select);
    touch(gridEn, 64, 67);
    press(gridEn, B);
    gridEn.options.palette = Palette::Blueberry;
    preview("list-en", gridEn);

    App english(sample, {true, Layout::Grid, Order::Biggest, Language::English, Palette::Grape});
    scan(english);
    press(english, R);
    for (unsigned i = 0; i < 12; ++i) {
        english.input({}, i * 100);
        preview(("animated" + std::to_string(i)).c_str(), english);
    }
    press(english, Select);
    touch(english, 157, 134);
    preview("english", english);
    press(english, B);
    press(english, L);
    press(english, Left);
    preview("system", english);
    press(english, A);
    if (!english.systemReview()) std::abort();
    hold(english, 2460, 100, L | R | X);
    preview("warning", english);
    press(english, B);
    for (auto tab : {Tab::Ctr, Tab::Twl}) {
        press(english, tab == Tab::Ctr ? L : R);
        press(english, Select);
        for (int j = 0; j < 4; ++j) press(english, Down);
        for (unsigned i = 0; i < unsigned(Palette::Count); ++i) {
            press(english, Right);
            const auto group = tab == Tab::Ctr ? "palette-ctr" : "palette";
            if (english.tab != tab || english.options.palette != Palette(i)) std::abort();
            preview((group + std::to_string(i)).c_str(), english);
        }
        press(english, B);
    }
    App nds(sample, Options{false, Layout::Grid, Order::Biggest, Language::English});
    scan(nds);
    nds.mode = Mode::Settings;
    nds.setting = 7;
    preview("nds-settings", nds);
    nds.mode = Mode::Forwarder;
    auto& panel = nds.forward;
    panel.folder = "/roms/nds";
    panel.files = {{"Homebrew", true}, {"Arcade.nds"}, {"Nova Hop.nds"}, {"Orbit.nds"},
                   {"Pico.nds"}, {"Pong.nds"}, {"Zigzag.nds"}};
    panel.cursor = 2;
    preview("nds-files", nds);
    panel.step = ForwardStep::Confirm;
    panel.game.path = "/roms/nds/Nova Hop.nds";
    panel.game.french = "Nova bondit";
    panel.game.english = "Nova Hop";
    panel.game.id = shortcutId(panel.game);
    panel.game.bytes = 8 * 1024 * 1024;
    Title sprite;
    animatedFixture(sprite);
    panel.game.icon = sprite.icon;
    panel.game.setupBytes = 3922068;
    preview("nds-setup", nds);
    panel.game.setupBytes = 0;
    nds.lang = {Language::French};
    preview("nds-confirm", nds);
    panel.step = ForwardStep::Result;
    preview("nds-result", nds);
    std::puts("OK - Checked both screen backgrounds for all six palettes on both tabs.");
}
