#pragma once

#include "app.hpp"
#include <algorithm>
#include <map>

namespace octet::test {

constexpr Id Program = 0x00040000F11E0000ULL;
constexpr Id Game = 0x00040000DEAD0100ULL;
constexpr Id Demo = 0x00040002DEAD0200ULL;
constexpr Id Update = 0x0004000EDEAD0100ULL;
constexpr Id Dlc = 0x0004008CDEAD0101ULL;
constexpr Id Dsi = 0x0004800441424344ULL;
constexpr Id System3ds = 0x0004001000022000ULL;
constexpr Id SystemDsi = 0x0004800542383841ULL;

struct Fixture : Service {
    Id active = Program;
    Language system = Language::French;
    unsigned groups = 0, singles = 0, metadataReads = 0;
    bool rejectGroups = false;
    bool badGroup = false;
    std::vector<Key> systemCalls;
    std::vector<Title> records;
    std::vector<Key> calls;
    std::map<Id, Error> readErrors;
    Error listErrors[2]{};
    Error deleteError = 0;
    bool pretendSuccess = false;
    bool writable = true;
    bool wrongId = false;
    Options saved;

    void add(Id id, const char* name, Bytes bytes, Medium medium = Medium::SD) {
        Title title;
        title.stamp = {{id, medium}, bytes, 0x40, 16};
        title.name = name;
        records.push_back(std::move(title));
    }
    void populate() {
        add(Game, "Archipel", 3ULL << 30);
        add(Demo, "Étoiles", 2ULL << 30);
        add(Update, "", 64ULL << 20);
        add(Dlc, "", 32ULL << 20);
        add(Dsi, "Fourmi", 8ULL << 20, Medium::Nand);
        add(System3ds, "Paramètres", 1ULL << 20, Medium::Nand);
        add(SystemDsi, "Réseau", 1ULL << 20, Medium::Nand);
    }
    Language systemLanguage() override { return system; }
    Id runningProgram() override { return active; }
    Space space(Tab tab) override {
        return tab == Tab::Ctr ? Space{60ULL << 30, 18840ULL << 20} : Space{240ULL << 20, 92ULL << 20};
    }
    Error list(Medium medium, std::vector<Id>& ids) override {
        ids.clear();
        for (const auto& t : records) if (t.stamp.key.medium == medium) ids.push_back(t.stamp.key.id);
        return listErrors[int(medium)];
    }
    Error lookup(Key key, Stamp& stamp) override {
        ++singles;
        return read(key, stamp);
    }
    Error lookupMany(Medium medium, const Id* ids, unsigned count, Stamp* out) override {
        ++groups;
        if (rejectGroups || !count || count > ScanBlock) return InvalidInventory;
        for (unsigned i = 0; i < count; ++i)
            if (auto err = read({ids[i], medium}, out[i])) return err;
        if (badGroup) ++out[0].key.id;
        return 0;
    }
    Error read(Key key, Stamp& stamp) {
        if (readErrors.count(key.id)) return readErrors.at(key.id);
        for (const auto& t : records) if (t.stamp.key == key) {
            stamp = t.stamp;
            if (wrongId) ++stamp.key.id;
            return 0;
        }
        return 0xD8A08004;
    }
    void metadata(Title& title) override {
        ++metadataReads;
        for (const auto& t : records) if (t.stamp.key == title.stamp.key) {
            title.name = t.name;
            title.english = t.english;
            title.icon = t.icon;
            title.animation = t.animation;
            break;
        }
    }
    Error removeUserTitle(Key key) override {
        calls.push_back(key);
        return remove(key);
    }
    Error removeSystemTitle(Key key) override {
        systemCalls.push_back(key);
        return remove(key);
    }
    Error remove(Key key) {
        if (!deleteError && !pretendSuccess)
            records.erase(std::remove_if(records.begin(), records.end(),
                          [=](const Title& t) { return t.stamp.key == key; }), records.end());
        return deleteError;
    }
    bool save(const Options& options) override {
        if (writable) saved = options;
        return writable;
    }
};

inline void finish(App& app) {
    while (app.mode == Mode::Scan) app.scanOne();
    while (app.preloadOne()) {}
}
inline void scan(App& app) { app.startScan(); finish(app); }
inline void press(App& app, unsigned key, std::uint64_t time = 0) {
    app.input({key, key}, time);
}
inline void touch(App& app, int x, int y) {
    app.input({0, 0, 0, x, y}, 0);
}
inline void hold(App& app, unsigned duration = HoldMs, std::uint64_t base = 100, unsigned chord = A | X) {
    app.input({}, base - 1);
    for (unsigned ms = 0; ms <= duration; ms += 20)
        app.input({ms == 0 ? chord : 0u, chord}, base + ms);
}

} // namespace octet::test
