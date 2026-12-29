#include "fixture.hpp"
#include "banner.hpp"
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

const fs::path Assets = "third_party/nds-forwarder/romfs";
const std::string GamePath = "/roms/nds/Nova Hop.nds";
constexpr Bytes AllFiles = 3922068;

struct Recorder {
    Key target;
    Package package;
    unsigned calls = 0;
    Error error = 0;
} installer;

Error recordInstall(Key target, const Package& package) {
    installer.target = target;
    installer.package = package;
    ++installer.calls;
    return installer.error;
}

struct Device : Fixture {
    SdForwarders* sd = nullptr;
    SdForwarders* forwarders() override { return sd; }
    bool sdFull = false, twlFull = false;
    Space space(Tab tab) override {
        if (tab == Tab::Ctr ? sdFull : twlFull) return {1024, 0};
        return Fixture::space(tab);
    }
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
    if (bytes.size() < 4 || std::memcmp(bytes.data(), "3DSX", 4)) return bytes;

    // Locate the exact template in the shipped application, independently
    // of the other files in RomFS and the compiler's constant layout.
    const auto srl = readFile(Assets.parent_path() / "template/sdcard.nds");
    auto pos = std::search(bytes.begin(), bytes.end(), srl.begin(), srl.end());
    CHECK(pos != bytes.end() && pos - bytes.begin() >= 0x3900);
    return {pos - 0x3900, pos + srl.size()};
}

void checkGenerated(const Package& cia, const NdsGame& game) {
    CHECK(cia.size() == 0x3900 + 0x2EE00);
    CHECK(matchesShortcut({game.id, Medium::Nand}, cia));
    CHECK(!matchesShortcut({game.id, Medium::SD}, cia));
    CHECK(!matchesShortcut({SystemDsi, Medium::Nand}, cia));
    const auto* srl = cia.data() + 0x3900;
    const auto path = "sd:" + game.path;
    CHECK(!std::memcmp(srl + 0x1D6A0, path.c_str(), path.size() + 1));
    for (unsigned i = 0; i < 8; ++i) {
        CHECK(cia.at(0x2A40 + 0x1DC + 7 - i) == std::uint8_t(game.id >> (8 * i)));
        CHECK(cia.at(0x2DC0 + 0x18C + 7 - i) == std::uint8_t(game.id >> (8 * i)));
    }
    const auto* banner = srl + 0x2CA00;
    Title title;
    CHECK(decodeBanner(title, banner, 0x23C0));
    CHECK(title.name == game.french);
    CHECK((title.english.empty() ? title.name : title.english) == game.english);
    CHECK(title.icon && (!game.icon || title.icon->pixels == game.icon->pixels));
    if (game.animated) {
        CHECK(title.animation);
        CHECK(!std::memcmp(game.banner.data() + 0x1240, banner + 0x1240, 0x1180));
    }
}

void checkPaths() {
    CHECK(validNdsPath("/test.nds") && validNdsPath("/Mes jeux/Île.NDS"));
    for (auto path : {"test.nds", "/", "/x", "/x.3ds", "/x.nds/", "/x\\z.nds",
                      "/a/../x.nds", "/./test.nds", "/bad\nname.nds", "sd:/test.nds",
                      "/.nds", "/x//y.nds", "/:bad.nds"})
        CHECK(!validNdsPath(path));
    CHECK(validNdsPath("/" + std::string(247, 'a') + ".nds"));
    CHECK(!validNdsPath("/" + std::string(248, 'a') + ".nds"));
    NdsGame game;
    game.path = "/a.nds";
    const auto id = shortcutId(game);
    CHECK(removable({id, Medium::Nand}, Program));
    game.path = "/A.NDS";
    CHECK(shortcutId(game) == id);
    game.path = "/b/a.nds";
    CHECK(shortcutId(game) != id);
    std::memcpy(game.header.data() + 12, "ABCE", 4);
    CHECK(shortcutId(game) == 0x0004800441424345ULL);
}

void checkTemplate(LauncherImage image, const NdsGame& game) {
    Package result;
    auto wrong = game;
    wrong.id = System3ds;
    CHECK(!buildShortcut(image, wrong, result));
    CHECK(!buildShortcut({image.data, 0x3800}, game, result));
    Package damaged(image.data, image.data + image.size);
    for (auto pos : {0, 0x2DC0 + 0x1DF, 0x3A00, 0x3900 + 0x1D6A4}) {
        damaged.at(pos) ^= 1;
        CHECK(!buildShortcut({damaged.data(), damaged.size()}, game, result) && result.empty());
        damaged.at(pos) ^= 1;
    }
    auto boundary = game;
    boundary.path = "/" + std::string(247, 'a') + ".nds";
    boundary.id = shortcutId(boundary);
    CHECK(buildShortcut(image, boundary, result));
    checkGenerated(result, boundary);
    for (auto pos : {0x2A40 + 0x1DC, 0x2DC0 + 0x18C, 0x3900 + 12, 0x3900 + 0x234}) {
        result.at(pos) ^= 1;
        CHECK(!matchesShortcut({boundary.id, Medium::Nand}, result));
        result.at(pos) ^= 1;
    }
}

void checkSdFiles(const fs::path& root) {
    unsigned count = 0;
    for (const auto& entry : fs::recursive_directory_iterator(Assets)) {
        if (!entry.is_regular_file()) continue;
        auto destination = root / entry.path().lexically_relative(Assets);
        CHECK(readFile(destination) == readFile(entry.path()));
        CHECK(!fs::exists(destination.string() + ".octet-part"));
        ++count;
    }
    CHECK(count == 6);
    CHECK(!fs::exists(root / "cias"));
}

void checkExistingSetup(Device& f, SdForwarders& sd, const fs::path& root) {
    const auto config = root / "_nds/ntr_forwarder.ini";
    const auto bootstrap = root / "_nds/nds-bootstrap-release.nds";
    const auto loader = root / "_nds/ntr-forwarder/sdcard.nds";
    const Package customConfig{'a', '=', '2'};
    const Package customBootstrap(2048, 0x55);
    saveFile(config, customConfig);
    saveFile(bootstrap, customBootstrap);
    fs::remove(root / "_nds/release-bootstrap.ver");
    NdsGame game;
    f.sdFull = true;
    CHECK(!sd.inspect(GamePath, game) && !game.setupBytes);
    CHECK(!sd.create(game));
    fs::remove(loader);
    CHECK(sd.inspect(GamePath, game) == NdsSdFull);
    f.sdFull = false;
    CHECK(!sd.inspect(GamePath, game) && game.setupBytes == 1693184);
    const auto temp = loader.string() + ".octet-part";
    saveFile(temp, {42});
    CHECK(sd.create(game) == NdsWriteFailed && readFile(temp) == Package{42});
    CHECK(!fs::exists(loader) && installer.calls == 2);
    fs::remove(temp);
    CHECK(!sd.create(game) && installer.calls == 3);
    CHECK(readFile(loader) == readFile(Assets / "_nds/ntr-forwarder/sdcard.nds"));
    CHECK(readFile(config) == customConfig && readFile(bootstrap) == customBootstrap);
    CHECK(!fs::exists(root / "_nds/release-bootstrap.ver"));

    installer.error = InvalidInventory;
    CHECK(sd.create(game) == InvalidInventory && installer.calls == 4);
    saveFile(loader, {7});
    CHECK(sd.create(game) == NdsInvalidFile && readFile(loader) == Package{7});
    CHECK(installer.calls == 4);
}

} // namespace

unsigned testForwarders(const char* launcher) {
    checkPaths();
    char temp[] = "build/sd-test-XXXXXX";
    CHECK(mkdtemp(temp));
    const fs::path root(temp);
    Device f;
    f.add(Game, "Fixture", 4096);
    auto bytes = launcherImage(launcher);
    const LauncherImage image{bytes.data(), bytes.size()};
    SdForwarders sd(f, root.string(), Assets.string(), image, recordInstall);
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

    const auto& path = GamePath;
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
    const auto noBanner = game;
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
    CHECK(game.animated && game.id == shortcutId(game) && game.setupBytes == AllFiles);
    CHECK(!fs::exists(root / "_nds"));

    touch(app, 52, SettingsTop + 7 * SettingsRow + 10);
    CHECK(app.forward.files.size() == 2 && app.forward.folder == "/roms/nds");
    press(app, A);
    CHECK(app.forward.folder == "/roms/nds/Homebrew");
    press(app, B);
    CHECK(app.forward.cursor == 0 && app.forward.folder == "/roms/nds");
    touch(app, 32, FilesTop + FileRow + 8);
    CHECK(app.forward.step == ForwardStep::Confirm && app.forward.game.id == game.id);
    press(app, X);
    touch(app, 130, 113);
    CHECK(app.forward.step == ForwardStep::Confirm && !app.forward.error);
    press(app, A);
    CHECK(app.forward.step == ForwardStep::Writing);
    app.suspend();
    app.createForwarder();
    CHECK(app.forward.step == ForwardStep::Files && !fs::exists(root / "_nds"));

    for (auto medium : {Medium::Nand, Medium::SD}) {
        f.add(game.id, "Taken", 1024, medium);
        CHECK(sd.create(game) == NdsIdTaken);
        f.records.pop_back();
        f.listErrors[int(medium)] = InvalidInventory;
        CHECK(sd.create(game) == InvalidInventory);
        f.listErrors[int(medium)] = 0;
    }
    f.active = game.id;
    CHECK(sd.create(game) == NdsIdTaken);
    f.active = 0;
    f.add(game.id, "Protected", 1024, Medium::Nand);
    CHECK(sd.create(game) == NdsIdTaken);
    f.records.pop_back();
    f.active = Program;
    f.sdFull = true;
    CHECK(sd.create(game) == NdsSdFull);
    f.sdFull = false;
    saveFile(file, demonstration(false));
    CHECK(sd.create(game) == NdsChanged);
    saveFile(file, demo);
    SdForwarders missing(f, root.string(), (root / "missing").string(), image, recordInstall);
    CHECK(missing.create(game) == NdsMissingData);
    Package scratch;
    CHECK(!buildShortcut({}, game, scratch));
    CHECK(!fs::exists(root / "_nds") && !installer.calls);

    if (image.size) {
        f.twlFull = true;
        CHECK(sd.create(game) == NdsNoSpace);
        f.twlFull = false;
        checkTemplate(image, game);
        CHECK(buildShortcut(image, noBanner, scratch));
        checkGenerated(scratch, noBanner);
        auto classic = demo;
        std::memcpy(classic.data() + 12, "ABCE", 4);
        classic[0x600] = 1;
        classic[0x601] = 0;
        saveFile(file, classic);
        NdsGame plain;
        CHECK(!sd.inspect(path, plain) && plain.banner.size() == 0x840 && !plain.animated);
        CHECK(sd.create(game) == NdsChanged);
        CHECK(buildShortcut(image, plain, scratch));
        checkGenerated(scratch, plain);
        saveFile(file, demo);

        press(app, A);
        touch(app, 130, 160);
        CHECK(app.forward.step == ForwardStep::Writing && !installer.calls);
        app.createForwarder();
        CHECK(app.forward.step == ForwardStep::Result && app.forward.changed && !app.forward.error);
        CHECK(installer.calls == 1 && installer.target.id == game.id);
        CHECK(installer.target.medium == Medium::Nand);
        checkGenerated(installer.package, game);
        checkSdFiles(root);
        saveFile("build/test-forwarder.cia", installer.package);
        saveFile("build/test-game.nds", demo);

        press(app, Select);
        finish(app);
        CHECK(app.mode == Mode::Settings && app.picked().count == 1);
        checkExistingSetup(f, sd, root);
        CHECK(readFile(file) == demo && readFile(sub / "Skip.sav") == Package{0x42});
        CHECK(f.calls.empty() && f.systemCalls.empty());
        std::puts("OK - Direct DSiWare install, offline setup, existing files and DS banners.");
        for (const auto& entry : fs::recursive_directory_iterator(Assets))
            if (entry.is_regular_file()) fs::remove(root / entry.path().lexically_relative(Assets));
        fs::remove(root / "_nds/ntr-forwarder");
        fs::remove(root / "_nds");
    } else CHECK(sd.create(game) == NdsNoTemplate);
    fs::remove(file);
    fs::remove(sub / "Skip.sav");
    fs::remove(sub / "Homebrew/Test.NDS");
    fs::remove(sub / "Homebrew");
    fs::remove(sub);
    fs::remove(root / "roms");
    CHECK(fs::remove(root));
    return checks;
}
