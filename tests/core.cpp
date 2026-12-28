#include "fixture.hpp"
#include "ui.hpp"
#include <cmath>
#include <set>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <random>

using namespace octet;
using namespace octet::test;

static unsigned checks;
#define CHECK(condition) do { ++checks; if (!(condition)) { \
    std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); std::exit(1); } } while (0)

static void policy() {
    CHECK(removable({Game}, Program));
    CHECK(removable({Demo}, Program));
    CHECK(removable({Update}, Program));
    CHECK(removable({Dlc}, Program));
    CHECK(removable({Dsi, Medium::Nand}, Program));
    CHECK(!removable({Dsi, Medium::SD}, Program));
    CHECK(!removable({Game, Medium::Nand}, Program));
    CHECK(!removable({Game}, 0));
    CHECK(!removable({Game}, Game));
    CHECK(!removable({Dlc}, Game));
    CHECK(!removable({Update}, Game ^ 0x20000000ULL));
    CHECK(Locale{}.fallbackName({Dsi, Medium::Nand}) == "TWL-ABCD");
    CHECK(!removable({Update}, Game));
    CHECK(!removable({0x0004000000000000ULL}, Program));
    CHECK(!removable({0x0003000412345678ULL, Medium::Nand}, Program));
    // Exhaustively check the high category field on both stores.
    for (unsigned category = 0; category < 65536; ++category) {
        Id id = 0x0004000012345600ULL | (Id(category) << 32);
        CHECK(removable({id, Medium::SD}, Program) ==
              (category == 0 || category == 2 || category == 0x0E || category == 0x8C));
        CHECK(removable({id, Medium::Nand}, Program) == (category == 0x8004));
        const bool system = category == 0x10 || category == 0x1B || category == 0x30 ||
                            category == 0x9B || category == 0xDB || category == 0x130 ||
                            category == 0x138 || category == 0x8005 || category == 0x800F;
        CHECK(systemRemovable({id, Medium::Nand}, Program) == system);
        CHECK(!systemRemovable({id, Medium::SD}, Program));
    }
}

static void formatAndSettings() {
    CHECK(Locale{}.sizeText(0) == "0 o");
    CHECK(Locale{}.sizeText(1023) == "1023 o");
    CHECK(Locale{}.sizeText(1024) == "1 Kio");
    CHECK(Locale{}.sizeText(1024 + 128) == "1,13 Kio");
    CHECK(Locale{}.sizeText(1536) == "1,5 Kio");
    CHECK(Locale{}.sizeText(444ULL << 20) == "444 Mio");
    CHECK(Locale{}.sizeText(4ULL << 30) == "4 Gio");
    CHECK(Locale{}.sizeText(1ULL << 40) == "1 Tio");
    CHECK(Locale{}.sizeText(UINT64_MAX) == "16 Eio");
    CHECK(Locale{}.blockText(1) == "1 bloc");
    CHECK(Locale{}.blockText(BlockSize) == "1 bloc");
    CHECK(Locale{}.blockText(BlockSize + 1) == "2 blocs");
    CHECK(Locale{}.blockText(4ULL << 30) == "32 768 blocs");
    CHECK(idText(Game) == "00040000DEAD0100");
    CHECK(hexCode(0xFFFFFFFEu) == "0xFFFFFFFE");
    CHECK(sortKey("Éléphant") == "elephant");
    for (int i = 0; i < 12; ++i) {
        Options opts{bool(i & 1), Layout((i >> 1) & 1), Order(i / 4)};
        auto encoded = encodeOptions(opts);
        CHECK(encodeOptions(decodeOptions(encoded)) == encoded);
        CHECK(!decodeOptions(encoded.substr(0, 8)).showSystem);
    }
    CHECK(!decodeOptions("OCT1\n119\n").showSystem);
    CHECK(!decodeOptions("OCT1\n111\nx").showSystem);
}

static void metadata() {
    Title t;
    std::vector<std::uint8_t> data(0x36C0);
    CHECK(!decodeSmdh(t, data.data(), data.size()));
    std::memcpy(data.data(), "SMDH", 4);
    data[8 + 0x200] = 'A';
    data[8 + 0x400] = 0xC9;
    data[0x24C0 + 2] = 0x1F;
    data[0x24C0 + 4 + 1] = 0xF8;
    data.back() = 0xAA;
    CHECK(!decodeSmdh(t, data.data(), data.size() - 1));
    CHECK(decodeSmdh(t, data.data(), data.size()));
    CHECK(t.name == "É" && t.english == "A");
    CHECK(t.icon && t.icon->pixels[1] == 0x1F);
    CHECK(t.icon->pixels[48] == 0xF800);
    CHECK(t.icon->pixels.back() == 0xAA00);
    data[8 + 0x400] = 0;
    CHECK(decodeSmdh(t, data.data(), data.size()) && t.name == "A");

    data.assign(0x23C0, 0);
    CHECK(!decodeBanner(t, data.data(), data.size()));
    data[0] = 3; data[1] = 1;
    data[0x20] = 0x21;
    data[0x222] = 31;
    data[0x225] = 0x7C;
    const char* text = "  Jeu\n2\nStudio";
    for (unsigned i = 0; text[i]; ++i) data[0x440 + 2 * i] = text[i];
    CHECK(!decodeBanner(t, data.data(), 0x840));
    CHECK(decodeBanner(t, data.data(), data.size()));
    CHECK(t.name == "Jeu 2");
    CHECK(t.icon->pixels[0] == 0xF800);
    CHECK(t.icon->pixels[2] == 31);
    std::uint8_t pair[] = {0x3D, 0xD8, 0x80, 0xDE, 0xFF, 0xDB};
    auto result = utf16Name(pair, 3, false);
    std::size_t offset = 0;
    CHECK(nextCodepoint(result, offset) == 0x1F680);
    CHECK(nextCodepoint(result, offset) == 0xFFFD);
    CHECK(offset == result.size());
}

static void inventory() {
    Fixture service;
    App app(service);
    scan(app);
    CHECK(app.mode == Mode::Browse && !app.current() && app.pages() == 0);
    press(app, X);
    CHECK(app.mode == Mode::Browse && service.calls.empty());
    service.populate();
    scan(app);
    CHECK(app.visible().size() == 4 && app.current()->stamp.key.id == Game);
    CHECK(app.total().bytes == (5ULL << 30) + (96ULL << 20));
    CHECK(app.titles[app.visible()[2]].name == "Archipel");
    CHECK(app.titles[app.visible()[3]].name == "Archipel");
    touch(app, 170, 160);
    CHECK(app.picked().count == 1);
    touch(app, 204, 14);
    CHECK(app.tab == Tab::Twl && app.picked().count == 0);
    CHECK(app.current()->stamp.key.id == Dsi);
    press(app, A);
    press(app, L);
    CHECK(app.picked().bytes == (3ULL << 30));
    press(app, Select);
    press(app, A);
    CHECK(service.saved.showSystem);
    finish(app);
    CHECK(app.mode == Mode::Settings);
    touch(app, 55, 66);
    CHECK(app.options.layout == Layout::List);
    press(app, B);
    CHECK(app.visible().size() == 5);
    press(app, Up);
    CHECK(app.current()->stamp.key.id == System3ds && !app.canPick(*app.current()));
    press(app, A);
    CHECK(app.picked().count == 1 && app.mode == Mode::Review && app.systemReview());
    press(app, B);
    CHECK(app.mode == Mode::Browse && !app.systemReview());
    press(app, B);
    CHECK(!app.picked().count);
    press(app, R);
    CHECK(app.picked().count == 1 && app.visible().size() == 2);
    press(app, Down);
    CHECK(!app.canPick(*app.current()));
    press(app, X);
    CHECK(app.batch.size() == 1 && app.batch[0].stamp.key.id == Dsi);
    press(app, B);
    press(app, Y);
    CHECK(app.current()->stamp.key.id == SystemDsi);
    touch(app, 299, 18);
    touch(app, 182, 50);
    press(app, B);
    CHECK(app.visible().size() == 1);
    CHECK(app.current()->stamp.key.id == Dsi);
    service.readErrors[Game] = 0xACED0001;
    scan(app);
    CHECK(app.unreadable == 1);
    press(app, L);
    CHECK(app.titles[app.visible().back()].error == 0xACED0001);
    service.wrongId = true;
    scan(app);
    CHECK(app.unreadable == app.titles.size());
    CHECK(!app.canPick(*app.current()));
    service.wrongId = false;
    service.active = 0;
    scan(app);
    CHECK(!app.canPick(*app.current()));
    service.records.push_back(service.records.front());
    scan(app);
    CHECK(app.inventoryError(Medium::SD) == InvalidInventory);
    CHECK(!app.current());
    press(app, R);
    CHECK(app.current());
}

static void prepare(App& app) {
    scan(app);
    press(app, A);
    press(app, Right);
    press(app, A);
    press(app, X);
    CHECK(app.mode == Mode::Review && app.batch.size() == 2);
}

static void confirmation() {
    Fixture service;
    service.populate();
    App app(service);
    prepare(app);
    for (unsigned ms = 0; ms < 3000; ms += 20) app.input({0, A | X}, ms);
    CHECK(app.mode == Mode::Review && !app.armed);
    hold(app, 1980, 3500);
    CHECK(app.holdMs == 1980 && app.mode == Mode::Review);
    app.input({0, X}, 5500);
    CHECK(!app.holdMs && !app.armed);
    hold(app, 1000, 5600);
    app.input({0, A | X}, 8000);
    CHECK(!app.holdMs && app.mode == Mode::Review);
    hold(app, 1000, 9000);
    app.suspend();
    CHECK(app.mode == Mode::Browse);
    press(app, X);
    touch(app, 145, 209);
    CHECK(app.mode == Mode::Browse && service.calls.empty());
    press(app, X);
    hold(app);
    CHECK(app.mode == Mode::Removing && service.calls.empty());
    app.removeNext();
    CHECK(app.mode == Mode::Removing && app.processed == 1);
    press(app, B);
    finish(app);
    CHECK(app.mode == Mode::Report && app.confirmed().count == 1);
    CHECK(app.batch[1].outcome == Outcome::Interrupted);
    CHECK(service.calls.size() == 1 && service.calls.front().id == Game);
    press(app, A);
    CHECK(app.mode == Mode::Browse && app.visible().size() == 3 && !app.picked().count);
}

static void outcomes() {
    for (int scenario = 0; scenario < 11; ++scenario) {
        Fixture service;
        service.populate();
        App app(service);
        prepare(app);
        hold(app);
        switch (scenario) {
        case 0: break;
        case 1: service.records[0].stamp.version++; break;
        case 2: service.records[0].stamp.bytes++; break;
        case 3: service.active = Game; break;
        case 4: service.readErrors[Game] = 0xD8A08004; break;
        case 5: service.deleteError = 0xF1230003; break;
        case 6: service.pretendSuccess = true; break;
        case 7: service.listErrors[0] = 0xC8804478; break;
        case 8: service.records[0].stamp.type++; break;
        case 9: app.batch[0].stamp.key = {System3ds, Medium::Nand}; break;
        case 10: service.active = 0; break;
        }
        while (app.mode == Mode::Removing) app.removeNext();
        finish(app);
        CHECK(app.mode == Mode::Report);
        switch (scenario) {
        case 0:
            CHECK(app.confirmed().bytes == (5ULL << 30) && service.calls.size() == 2);
            break;
        case 5:
            CHECK(service.calls.size() == 1 && app.batch[0].outcome == Outcome::Failed);
            CHECK(app.batch[1].outcome == Outcome::Interrupted);
            break;
        case 6: CHECK(app.batch[0].outcome == Outcome::StillThere); break;
        case 7: CHECK(app.batch[0].outcome == Outcome::Unverified); break;
        default:
            CHECK(service.calls.empty() && app.batch[0].outcome == Outcome::Refused);
            CHECK(app.batch[1].outcome == Outcome::Interrupted);
        }
        CHECK(app.confirmed().count == (scenario ? 0u : 2u));
    }
}

static void navigation() {
    Fixture service;
    for (unsigned i = 0; i < 55; ++i)
        service.add(Game + (i << 8), "Test", (i + 1) * 1024);
    App app(service);
    scan(app);
    CHECK(app.pages() == 4);
    press(app, NextPage);
    CHECK(app.position() == 18);
    press(app, Select);
    touch(app, 200, SettingsTop + 5 * SettingsRow + SettingsRow / 2);
    CHECK(app.picked().count == 18);
    press(app, X);
    CHECK(app.reviewPages() == 5);
    press(app, Left);
    CHECK(app.reviewPage == 4);
    press(app, B);
    std::mt19937 gen(121);
    for (unsigned i = 0; i < 15000; ++i) {
        static constexpr unsigned keys[] = {Up, Down, Left, Right, PrevPage, NextPage, Y, A, B};
        press(app, keys[gen() % 9]);
        if (i % 79 == 0) {
            press(app, Select); touch(app, 80, 69); press(app, B);
        }
        CHECK(app.position() < app.visible().size() && app.current());
        CHECK(app.page() < app.pages());
    }
    CHECK(service.calls.empty());
}

static void languagesAndPalettes() {
    const Locale en{Language::English};
    CHECK(en.sizeText(1536) == "1.5 KiB");
    CHECK(en.blockText(4ULL << 30) == "32,768 blocks");
    CHECK(en.titleCount(0) == "0 titles" && en.titleCount(1) == "1 title");
    CHECK(en.fallbackName({0x0004013800000002ULL, Medium::Nand}) == "Firmware 00000002");
    CHECK(resolveLanguage(Language::System, Language::System) == Language::English);
    const auto legacy = decodeOptions("OCT1\n112\n");
    CHECK(legacy.showSystem && legacy.layout == Layout::List && legacy.order == Order::Smallest);
    CHECK(legacy.language == Language::System && legacy.palette == Palette::Melon);
    CHECK(!decodeOptions("OCT2\n11116\n").showSystem && !decodeOptions("OCT2\n10030\n").showSystem);
    CHECK(!decodeOptions("OCT2\n10000\nx").showSystem);
    for (int l = 0; l < 3; ++l) for (int p = 0; p < int(Palette::Count); ++p) {
        Options o{true, Layout::List, Order::Name, Language(l), Palette(p)};
        const auto restored = decodeOptions(encodeOptions(o));
        CHECK(restored.language == Language(l) && restored.palette == Palette(p));
        CHECK(std::strlen(en.paletteName(Palette(p))) > 2);
    }
    Fixture f;
    f.system = Language::English;
    f.add(Game, "Archipel", 500);
    f.records.front().english = "Islands";
    f.add(Dlc, "", 85);
    App app(f);
    scan(app);
    CHECK(app.lang.en() && app.current()->name == "Islands");
    CHECK(app.titles[app.visible()[1]].name == "Islands");
    press(app, A);
    press(app, Select);
    touch(app, 150, SettingsTop + 3 * SettingsRow + SettingsRow / 2);
    CHECK(!app.lang.en() && app.current()->name == "Archipel");
    CHECK(app.picked().count == 1 && app.titles[app.visible()[1]].name == "Archipel");
    CHECK(f.saved.language == Language::French && f.metadataReads == 2);
    press(app, Right);
    CHECK(app.lang.en() && f.saved.language == Language::English);
    press(app, Right);
    CHECK(app.lang.en() && f.saved.language == Language::System);
    touch(app, 24, 134);
    CHECK(f.saved.palette == Palette::Kiwi);
    press(app, Left);
    press(app, Left);
    CHECK(f.saved.palette == Palette::Pitaya);
    App restored(f, f.saved);
    CHECK(restored.options.palette == Palette::Pitaya && restored.lang.en());
    f.writable = false;
    press(app, Right);
    CHECK(app.message.find("SD card") != std::string::npos);
    press(app, B);
    touch(app, 33, 231);
    CHECK(app.mode == Mode::Browse && app.picked().count == 1 && !app.quit);
    touch(app, 299, 229);
    CHECK(app.mode == Mode::Browse && !app.quit);
    Input swipe;
    swipe.swipe = 1;
    app.input(swipe, 100);
    CHECK(app.current()->stamp.key.id == Dlc);
    swipe.swipe = -1;
    app.input(swipe, 200);
    CHECK(app.current()->stamp.key.id == Game);
    touch(app, 162, 228);
    CHECK(app.quit);
}

static void groupedRead() {
    Fixture f;
    for (unsigned i = 0; i < 300; ++i) f.add(Game + (i << 8), "Test", 300 - i);
    for (unsigned i = 0; i < 100; ++i) f.add(System3ds + (i << 8), "NAND", 10, Medium::Nand);
    App app(f);
    scan(app);
    CHECK(app.visible().size() == 300 && app.titles.size() == 300 && f.metadataReads == 300);
    CHECK(f.groups == 10 && !f.singles);
    press(app, A);
    press(app, Select);
    press(app, A);
    finish(app);
    CHECK(f.groups == 24 && f.metadataReads == 400 && app.picked().count == 1);
    CHECK(app.titles.size() == 400 && !f.singles);
    press(app, B);
    press(app, X);
    hold(app);
    app.removeNext();
    finish(app);
    CHECK(app.confirmed().count == 1 && f.singles == 1);
    CHECK(f.metadataReads == 400 && f.groups == 38);
    std::printf("Scan: 300 user + 100 hidden -> 10 grouped calls, 300 metadata reads. "
                "After deletion (399 visible): 14 grouped calls, 0 metadata reads, 1 live recheck.\n");
    f.rejectGroups = true;
    scan(app);
    CHECK(f.singles == 400 && app.titles.size() == 399 && app.unreadable == 0);
    f.rejectGroups = false;
    f.badGroup = true;
    scan(app);
    CHECK(f.singles == 414 && !app.unreadable);
    f.badGroup = false;
    f.readErrors[Game + 0x100] = 0xBEEF;
    scan(app);
    CHECK(app.unreadable == 1 && app.titles[app.visible().back()].error == 0xBEEF);

    Fixture g;
    g.add(Game, "Base", 100);
    g.records.front().icon = std::make_shared<Icon>();
    g.add(Update, "", 50);
    App other(g);
    scan(other);
    CHECK(other.titles[other.visible()[1]].icon != nullptr);
    press(other, A);
    press(other, X);
    hold(other);
    other.removeNext();
    finish(other);
    CHECK(!other.current()->icon && other.current()->name != "Base");
}

static void dsAnimation() {
    std::vector<std::uint8_t> data(0x23C0);
    auto word = [&](int offset, unsigned value) {
        data[offset] = value & 255;
        data[offset + 1] = (value >> 8) & 255;
    };
    word(0, 0x0103);
    data[0x340] = 'E';
    data[0x440] = 'F';
    data[0x20] = 1;
    word(0x222, 0x03E0);
    data[0x1240] = 1;
    data[0x1240 + 7 * 512] = 2;
    word(0x2242, 0x001F);
    word(0x2240 + 7 * 32 + 4, 0x7C00);
    word(0x2340, 6);
    word(0x2342, 0x7F06);
    word(0x2344, 0x8006);
    word(0x2346, 0xC006);
    Title t;
    CHECK(decodeBanner(t, data.data(), data.size()));
    CHECK(t.english == "E" && t.name == "F");
    CHECK(t.animation && t.icon && t.animation->duration == 24);
    CHECK(t.icon->pixels[0] == 0xF800);
    CHECK(!t.animation->render(*t.icon, 99));
    CHECK(t.animation->render(*t.icon, 100) && t.icon->pixels[47] == 0x001F);
    CHECK(t.animation->render(*t.icon, 200) && t.icon->pixels[47 * 48] == 0xF800);
    CHECK(t.animation->render(*t.icon, 300) && t.icon->pixels.back() == 0xF800);
    CHECK(t.animation->render(*t.icon, 400) && t.icon->pixels[0] == 0xF800);
    CHECK(!t.animation->render(*t.icon, 4000000400ULL));
    Fixture f;
    t.stamp = {{Dsi, Medium::Nand}, 42, 0x40, 10};
    f.records.push_back(t);
    App app(f);
    scan(app);
    app.afterFrame();
    app.input({}, 100);
    CHECK(!app.dirty);
    press(app, R, 100);
    CHECK(app.current()->icon->pixels[47] == 0x001F);
    app.afterFrame();
    app.input({}, 195);
    CHECK(!app.dirty);
    app.input({}, 205);
    CHECK(app.dirty && app.current()->icon->pixels[47 * 48] == 0xF800);
    CHECK(decodeBanner(t, data.data(), data.size() - 1) && !t.animation);
    CHECK(t.icon && t.icon->pixels[0] == 0x07E0);
    word(0x2342, 0x0100);
    CHECK(decodeBanner(t, data.data(), data.size()) && !t.animation);
    word(0x2340, 0);
    CHECK(decodeBanner(t, data.data(), data.size()) && !t.animation);
    for (int i = 0; i < 64; ++i) word(0x2340 + i * 2, 0x00FF);
    CHECK(decodeBanner(t, data.data(), data.size()) && t.animation->duration == 64 * 255);
}

static void systemConfirmation() {
    constexpr unsigned chord = L | R | X;
    CHECK(!systemRemovable({System3ds, Medium::Nand}, 0));
    CHECK(!systemRemovable({System3ds, Medium::Nand}, System3ds));
    CHECK(!systemRemovable({SystemDsi, Medium::Nand}, SystemDsi));
    CHECK(!systemRemovable({0x0004013800000000ULL, Medium::Nand}, Program));
    Fixture page;
    page.populate();
    App normal(page, Options{true});
    scan(normal);
    press(normal, Select);
    touch(normal, 90, 156);
    CHECK(normal.mode == Mode::Browse && normal.picked().count == 4);
    press(normal, X);
    CHECK(normal.batch.size() == 4 && !normal.systemReview());
    for (const auto& entry : normal.batch) CHECK(userKind(kindOf(entry.stamp.key)));
    hold(normal, SystemHoldMs, 100, chord);
    CHECK(normal.mode == Mode::Review && !normal.holdMs && page.systemCalls.empty());
    press(normal, B);

    for (const auto id : {System3ds, SystemDsi, Id(0x0004013800000002ULL)}) {
        for (int scenario = 0; scenario < 12; ++scenario) {
            Fixture f;
            f.add(id, "Test fixture", 800, Medium::Nand);
            App app(f, Options{true});
            scan(app);
            if (id == SystemDsi) press(app, R);
            CHECK(app.current() && !app.canPick(*app.current()) && app.canInspectSystem(*app.current()));
            press(app, X);
            CHECK(app.mode == Mode::Browse && !app.systemReview());
            press(app, A);
            CHECK(app.mode == Mode::Review && app.systemReview() && app.batch.size() == 1);
            for (unsigned ms = 0; ms <= SystemHoldMs; ms += 20) app.input({0, chord}, ms);
            CHECK(app.mode == Mode::Review && !app.armed);
            hold(app, 5500, 6100);
            CHECK(app.mode == Mode::Review && app.holdMs == 0);
            hold(app, 4980, 12000, chord);
            CHECK(app.holdMs == 4980 && app.mode == Mode::Review);
            Input contact{0, chord};
            contact.touching = true;
            app.input(contact, 17000);
            CHECK(app.mode == Mode::Review && !app.armed && !app.holdMs);
            app.suspend();
            CHECK(!app.systemReview() && app.mode == Mode::Browse);
            press(app, A);
            press(app, B);
            CHECK(!app.systemReview() && app.mode == Mode::Browse);
            press(app, A);
            hold(app, SystemHoldMs, 20000, chord);
            CHECK(app.mode == Mode::Removing && f.systemCalls.empty());
            switch (scenario) {
            case 0: break;
            case 1: app.batch.front().stamp.key = {Game, Medium::SD}; break;
            case 2: f.active = id; break;
            case 3: f.records.front().stamp.version++; break;
            case 4: app.options.showSystem = false; break;
            case 5: app.batch.push_back(app.batch.front()); break;
            case 6: f.active = 0; break;
            case 7: f.deleteError = 0xDEAD; break;
            case 8: f.pretendSuccess = true; break;
            case 9: f.listErrors[1] = 0xFA11; break;
            case 10: app.batch.front().stamp.key.id ^= 0x100; break;
            case 11: press(app, B); break;
            }
            app.removeNext();
            finish(app);
            CHECK(app.mode == Mode::Report && f.calls.empty());
            CHECK(app.confirmed().count == (scenario ? 0u : 1u));
            const auto outcome = app.batch.front().outcome;
            switch (scenario) {
            case 0: CHECK(outcome == Outcome::Removed && f.records.empty()); break;
            case 7: CHECK(outcome == Outcome::Failed); break;
            case 8: CHECK(outcome == Outcome::StillThere); break;
            case 9: CHECK(outcome == Outcome::Unverified); break;
            case 11: CHECK(outcome == Outcome::Interrupted); break;
            default: CHECK(outcome == Outcome::Refused); break;
            }
            const bool called = !scenario || scenario == 7 || scenario == 8 || scenario == 9;
            CHECK(f.systemCalls.size() == unsigned(called));
            if (called) CHECK(f.systemCalls.front().id == id);
            press(app, A);
            CHECK(!app.systemReview() && app.mode == Mode::Browse);
        }
    }
}

static void pageFirst() {
    Fixture f;
    for (unsigned i = 0; i < 80; ++i) f.add(Game + (i << 8), i == 79 ? "Alfa" : "Zulu", 80 - i);
    f.add(Dsi, "Fourmi", 1, Medium::Nand);
    App app(f);
    app.startScan();
    while (app.mode == Mode::Scan) app.scanOne();
    CHECK(app.mode == Mode::Browse && app.current()->detailsReady);
    CHECK(app.titles.size() == 81 && f.groups == 4 && f.metadataReads == 1);
    CHECK(app.total().bytes == 3240);
    press(app, NextPage);
    CHECK(!app.current()->detailsReady);
    press(app, A);
    CHECK(app.current()->detailsReady && app.current()->selected && f.metadataReads == 2);
    press(app, X);
    CHECK(app.batch.size() == 1 && app.batch[0].name == "Zulu");
    CHECK(!app.preloadOne());
    press(app, B);
    press(app, NextPage);
    CHECK(!app.current()->detailsReady);
    CHECK(app.preloadOne() && app.current()->detailsReady);
    CHECK(f.metadataReads == 3);
    press(app, Select);
    touch(app, 183, 156);
    CHECK(app.mode == Mode::Scan && app.readingIcons());
    while (app.mode == Mode::Scan) app.scanOne();
    CHECK(app.mode == Mode::Browse && app.picked().count == 19);
    press(app, X);
    for (const auto& entry : app.batch) CHECK(entry.name == "Zulu");
    press(app, B);
    press(app, R);
    CHECK(!app.current()->detailsReady);
    CHECK(app.preloadOne() && app.current()->name == "Fourmi");
    press(app, L);
    const auto id = app.current()->stamp.key.id;
    press(app, Y);
    CHECK(app.mode == Mode::Scan && app.readingIcons());
    finish(app);
    CHECK(app.mode == Mode::Browse && app.options.order == Order::Name);
    CHECK(app.current()->stamp.key.id == id && f.metadataReads == 81);
    CHECK(app.titles[app.visible()[0]].name == "Alfa" && !app.preloadOne());
    CHECK(app.picked().count == 19 && f.calls.empty() && f.systemCalls.empty());

    // Loading an alphabetized CTR library should not block on DSi banners.
    Fixture names;
    names.add(Game, "Tulip", 10);
    names.add(Dsi, "Zinnia", 6, Medium::Nand);
    names.add(Dsi + 1, "Aster", 4, Medium::Nand);
    App alphabetical(names, Options{false, Layout::Grid, Order::Name});
    alphabetical.startScan();
    while (alphabetical.mode == Mode::Scan) alphabetical.scanOne();
    CHECK(names.metadataReads == 1 && alphabetical.current()->name == "Tulip");
    press(alphabetical, R);
    CHECK(alphabetical.readingIcons() && alphabetical.scanCount() == 2);
    finish(alphabetical);
    CHECK(alphabetical.titles[alphabetical.visible().front()].name == "Aster");
    CHECK(names.metadataReads == 3);
    press(alphabetical, L);
    CHECK(alphabetical.mode == Mode::Browse && alphabetical.current()->name == "Tulip");

    Fixture updates;
    updates.add(Game, "Linked", 100);
    updates.add(Update, "", 9999);
    for (unsigned i = 0; i < 48; ++i) updates.add(Demo + i * 256, "Other", 1000);
    App linked(updates);
    linked.startScan();
    while (linked.mode == Mode::Scan) linked.scanOne();
    CHECK(linked.current()->stamp.key.id == Update && linked.current()->name == "Linked");
    CHECK(updates.metadataReads == 2);

    Fixture system;
    system.add(SystemDsi, "Test system", 10, Medium::Nand);
    App systemApp(system, Options{true});
    systemApp.startScan();
    while (systemApp.mode == Mode::Scan) systemApp.scanOne();
    CHECK(system.metadataReads == 0);
    press(systemApp, R);
    press(systemApp, A);
    CHECK(systemApp.mode == Mode::Review && systemApp.batch.front().name == "Test system");
    CHECK(systemApp.systemReview() && !systemApp.preloadOne());
}

static double luminance(Color color) {
    auto channel = [](unsigned value) {
        const double v = (value & 255) / 255.0;
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(color >> 16) + 0.7152 * channel(color >> 8) + 0.0722 * channel(color);
}

static void themes() {
    using namespace octet::ui;
    auto readable = [](Color light, Color dark) {
        return (luminance(light) + 0.05) / (luminance(dark) + 0.05) >= 4.5;
    };
    std::set<Color> backgrounds;
    for (unsigned i = 0; i < unsigned(Palette::Count); ++i) {
        for (auto tab : {Tab::Ctr, Tab::Twl}) {
            const auto& p = theme(Palette(i), tab);
            CHECK(backgrounds.insert(p.bg).second);
            CHECK(luminance(p.bg) < luminance(p.slot));
            CHECK(luminance(p.slot) < luminance(p.bar));
            CHECK(luminance(p.bar) < luminance(p.surface));
            CHECK(luminance(p.surface) < luminance(p.line));
            for (auto fg : {Text, Muted, p.accent, Sky, Grape})
                CHECK(readable(fg, p.highlight));
            for (auto fg : {Text, Muted, Dim, Red, Gold, p.accent})
                CHECK(readable(fg, p.bar));
            CHECK(readable(Text, p.line));
            CHECK(readable(p.accent, p.pressed));
            CHECK(readable(p.accent, Ink));
        }
    }
    CHECK(readable(Red, RedBg));
    CHECK(readable(Text, RedBg));
}

unsigned testForwarders(const char* launcher);

int main(int argc, char** argv) {
    policy(); formatAndSettings(); metadata(); inventory(); confirmation(); outcomes(); navigation();
    languagesAndPalettes(); themes(); groupedRead(); dsAnimation(); systemConfirmation(); pageFirst();
    checks += testForwarders(argc > 1 ? argv[1] : nullptr);
    std::printf("OK - %u checks, 14 suites. No console services used.\n", checks);
}
