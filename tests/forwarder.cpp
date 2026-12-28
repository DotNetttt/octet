#include "fixture.hpp"
#include "banner.hpp"
#include "nds.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace octet;
using namespace octet::test;
namespace fs = std::filesystem;

namespace {
unsigned checks;
#define CHECK(condition) do { ++checks; if (!(condition)) { \
    std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); std::exit(1); } } while (0)

Package installed;
Error recordInstall(const Package& package) {
    installed = package;
    return 0;
}

struct Device : Fixture {
    SdForwarders* sd = nullptr;
    SdForwarders* forwarders() override { return sd; }
};

Package readFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    CHECK(in);
    return {std::istreambuf_iterator<char>(in), {}};
}

void saveFile(const fs::path& path, const Package& file) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(file.data()), file.size());
    CHECK(out);
}

void word(Package& file, unsigned offset, unsigned n) {
    for (unsigned i = 0; i < 4; ++i) file.at(offset + i) = std::uint8_t(n >> (8 * i));
}

Package demonstration(bool banner = true) {
    Package file(0x600);
    word(file, 0x20, 0x200);
    word(file, 0x2C, 0x100);
    word(file, 0x30, 0x400);
    word(file, 0x3C, 0x100);
    if (banner) {
        word(file, 0x68, 0x600);
        const auto data = sampleBanner();
        file.insert(file.end(), data.begin(), data.end());
    }
    return file;
}

Package launcherImage(const char* path) {
    if (!path) return {};
    auto bytes = readFile(path);
    if (bytes.size() > 4 && !std::memcmp(bytes.data(), "3DSX", 4)) {
        const std::uint8_t header[] = {
            0x20,0x20,0,0,0,0,0,0,0,10,0,0,0x50,3,0,0,0x34,11,0,0,0xC0,0x3A,0,0
        };
        auto start = std::search(bytes.begin(), bytes.end(), std::begin(header), std::end(header));
        CHECK(bytes.end() - start >= 32);
        const std::size_t length = 0x3900 + start[24] + 256 * start[25] + 65536 * start[26] + 0x3AC0;
        CHECK(length <= std::size_t(bytes.end() - start));
        return {start, start + length};
    }
    return bytes;
}

void checkGenerated(const Package& cia, const NdsGame& game) {
    CHECK(cia.size() > 0x7400);
    CHECK(std::search(cia.begin(), cia.end(), game.path.begin(), game.path.end()) != cia.end());
    const std::string marker = OCTET_PATH_MARKER;
    CHECK(std::search(cia.begin(), cia.end(), marker.begin(), marker.end()) == cia.end());
    const auto* icon = cia.data() + cia.size() - 0x36C0;
    Title title;
    CHECK(decodeSmdh(title, icon, 0x36C0));
    CHECK(title.name == game.french && title.english == game.english);
    CHECK(title.icon && game.icon && title.icon->pixels == game.icon->pixels);
    for (unsigned i = 0; i < 8; ++i) {
        CHECK(cia.at(0x3900 + 0x118 + i) == std::uint8_t(game.id >> (8 * i)));
        CHECK(cia.at(0x2DC0 + 0x18C + 7 - i) == std::uint8_t(game.id >> (8 * i)));
    }
}

} // namespace

unsigned testForwarders(const char* launcher) {
    CHECK(validNdsPath("/test.nds") && validNdsPath("/Mes jeux/Île.NDS"));
    for (auto path : {"test.nds", "/", "/x", "/x.3ds", "/x.nds/", "/x\\z.nds",
                      "/a/../x.nds", "/./test.nds", "/bad\nname.nds", "sd:/test.nds",
                      "/.nds", "/x//y.nds", "/:bad.nds"})
        CHECK(!validNdsPath(path));
    CHECK(!validNdsPath("/" + std::string(250, 'a') + ".nds"));
    CHECK(shortcutId("/a.nds") == shortcutId("/A.NDS"));
    CHECK(shortcutId("/b/a.nds") != shortcutId("/a.nds"));
    CHECK(removable({shortcutId("/a.nds")}, Program));

    char temp[] = "build/sd-test-XXXXXX";
    CHECK(mkdtemp(temp));
    fs::path root(temp);
    Device f;
    f.add(Game, "Fixture", 4096);
    auto image = launcherImage(launcher);
    SdForwarders sd(f, root.string(), {image.data(), image.size()}, recordInstall);
    f.sd = &sd;
    App app(f);
    scan(app);
    press(app, A);
    press(app, Select);
    press(app, Up);
    CHECK(app.setting == 7);
    press(app, A);
    CHECK(app.mode == Mode::Forwarder && app.forward.folder == "/" && app.forward.files.empty());
    press(app, B);
    CHECK(app.mode == Mode::Settings);

    const std::string path = "/roms/nds/Nova Hop.nds";
    const auto sub = root / "roms/nds";
    fs::create_directories(sub / "Homebrew");
    const auto demo = demonstration();
    const auto file = sub / "Nova Hop.nds";
    saveFile(file, demo);
    saveFile(sub / "Skip.sav", {0x42});
    saveFile(sub / "Homebrew/Test.NDS", demonstration(false));
    std::vector<NdsEntry> files;
    CHECK(!sd.list("/roms/nds", files) && files.size() == 2);
    CHECK(files.front().directory && files.front().name == "Homebrew");
    CHECK(sd.list("/../", files) == NdsPathInvalid && files.empty());
    NdsGame game;
    CHECK(!sd.inspect("/roms/nds/Homebrew/Test.NDS", game));
    CHECK(game.english == "Test" && game.french == "Test" && !game.icon);
    CHECK(sd.inspect("/missing.nds", game) == NdsUnreadable);
    CHECK(sd.inspect("/roms/nds/Skip.sav", game) == NdsPathInvalid);
    auto invalid = demo;
    word(invalid, 0x68, 0xFFFFFFFEu);
    saveFile(file, invalid);
    CHECK(sd.inspect(path, game) == NdsInvalid);
    word(invalid, 0x2C, 0xFFFFFFFFu);
    saveFile(file, invalid);
    CHECK(sd.inspect(path, game) == NdsInvalid);
    saveFile(file, {1, 2, 3});
    CHECK(sd.inspect(path, game) == NdsInvalid);
    saveFile(file, demo);
    CHECK(!sd.inspect(path, game));
    CHECK(game.icon && game.french == "Nova bondit" && game.english == "Nova Hop");
    CHECK(!game.loaderReady && !game.exported && game.id == shortcutId(path));
    CHECK(sd.create(game, true) == NdsNoLoader);
    CHECK(installed.empty());

    touch(app, 52, SettingsTop + 7 * SettingsRow + 10);
    CHECK(app.forward.files.size() == 2 && app.forward.folder == "/roms/nds");
    press(app, A);
    CHECK(app.forward.folder == "/roms/nds/Homebrew");
    press(app, B);
    CHECK(app.forward.cursor == 0 && app.forward.folder == "/roms/nds");
    touch(app, 32, FilesTop + FileRow + 8);
    CHECK(app.forward.step == ForwardStep::Confirm && app.forward.game.id == game.id);
    press(app, X);
    CHECK(app.forward.step == ForwardStep::Confirm && app.forward.error == NdsNoLoader);
    press(app, A);
    CHECK(app.forward.step == ForwardStep::Writing);
    app.suspend();
    app.createForwarder();
    CHECK(app.forward.step == ForwardStep::Files && !fs::exists(root / "cias"));

    f.add(game.id, "Taken", 1024);
    CHECK(sd.create(game, false) == NdsIdTaken);
    f.records.pop_back();
    f.listErrors[0] = InvalidInventory;
    CHECK(sd.create(game, false) == InvalidInventory);
    f.listErrors[0] = 0;
    saveFile(file, demonstration(false));
    CHECK(sd.create(game, false) == NdsChanged);
    saveFile(file, demo);
    Package scratch;
    CHECK(!buildShortcut({}, game, scratch));
    if (!image.empty()) {
        auto wrong = game;
        wrong.id = System3ds;
        CHECK(!buildShortcut({image.data(), image.size()}, wrong, scratch));
        CHECK(!buildShortcut({image.data(), 0x3800}, game, scratch));
        auto damaged = image;
        damaged[0x3A00] = 0;
        CHECK(!buildShortcut({damaged.data(), damaged.size()}, game, scratch) && scratch.empty());

        press(app, A);
        touch(app, 130, 113);
        app.createForwarder();
        CHECK(app.forward.step == ForwardStep::Result && !app.forward.error);
        auto output = fs::path(root.string() + game.output());
        auto cia = readFile(output);
        checkGenerated(cia, game);
        CHECK(sd.create(game, false) == NdsOutputExists && readFile(output) == cia);
        saveFile("build/test-forwarder.cia", cia);
        saveFile("build/test-game.nds", demo);

        f.add(YANBF_BOOTSTRAP_ID, "Test loader", 1024, Medium::Nand);
        fs::create_directories(root / "_nds/ntr-forwarder");
        const auto loader = fs::path(root.string() + YANBF_LOADER);
        saveFile(loader, {0x42});
        press(app, B);
        press(app, A);
        CHECK(app.forward.game.loaderReady && app.forward.game.exported);
        press(app, X);
        CHECK(app.forward.step == ForwardStep::Writing && installed.empty());
        fs::remove(loader);
        app.createForwarder();
        CHECK(app.forward.error == NdsNoLoader && installed.empty());
        saveFile(loader, {0x43});
        press(app, B);
        press(app, A);
        touch(app, 166, 165);
        app.createForwarder();
        CHECK(app.forward.changed && installed == cia && !app.forward.error);
        press(app, Select);
        finish(app);
        CHECK(app.mode == Mode::Settings && app.picked().count == 1);
        CHECK(readFile(file) == demo && readFile(sub / "Skip.sav") == Package{0x42});
        CHECK(f.calls.empty() && f.systemCalls.empty());
        std::puts("OK - NDS browser, launcher metadata, SD export and isolated install callback.");
        fs::remove(output);
        fs::remove(loader);
        fs::remove(root / "_nds/ntr-forwarder");
        fs::remove(root / "_nds");
        fs::remove(root / "cias");
    } else CHECK(sd.create(game, false) == NdsNoTemplate);
    fs::remove(file);
    fs::remove(sub / "Skip.sav");
    fs::remove(sub / "Homebrew/Test.NDS");
    fs::remove(sub / "Homebrew");
    fs::remove(sub);
    fs::remove(root / "roms");
    CHECK(fs::remove(root));
    return checks;
}
