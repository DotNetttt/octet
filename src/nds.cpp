#include "forwarder.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <dirent.h>
#include <sys/stat.h>

namespace octet {
namespace {

bool validPath(const std::string& path) {
    if (path.empty() || path.front() != '/' || path.size() > NdsPathBytes ||
        path.find("//") != std::string::npos || path.find("/.") != std::string::npos)
        return false;
    for (unsigned char c : path)
        if (c < 32 || c == 127 || c == '\\' || c == ':') return false;
    return true;
}

bool ndsExtension(const std::string& name) {
    if (name.size() <= 4) return false;
    auto suffix = name.substr(name.size() - 4);
    for (char& c : suffix) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return suffix == ".nds";
}

std::uint32_t word(const std::uint8_t* p) {
    return p[0] | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) |
           (std::uint32_t(p[3]) << 24);
}

bool section(const std::uint8_t* descriptor, Bytes bytes) {
    const auto offset = word(descriptor), size = word(descriptor + 12);
    return offset >= 0x160 && size && offset <= bytes && size <= bytes - offset;
}

Error readGame(const std::string& location, NdsGame& game) {
    struct stat s{};
    if (stat(location.c_str(), &s) || !S_ISREG(s.st_mode)) return NdsUnreadable;
    if (s.st_size < 0x160 || s.st_size > 0x7FFFFFFF) return NdsInvalid;
    game.bytes = Bytes(s.st_size);
    const auto closeFile = [](FILE* stream) { std::fclose(stream); };
    std::unique_ptr<FILE, decltype(closeFile)> f(std::fopen(location.c_str(), "rb"), closeFile);
    if (!f) return NdsUnreadable;
    std::uint8_t header[0x160];
    if (std::fread(header, 1, sizeof(header), f.get()) != sizeof(header)) return NdsUnreadable;
    if (!section(header + 0x20, game.bytes) || !section(header + 0x30, game.bytes))
        return NdsInvalid;

    std::copy_n(header, game.header.size(), game.header.begin());

    // Header and banner only. Never copy a game or its save into the package.
    const auto offset = word(header + 0x68);
    Title banner;
    if (offset) {
        if (offset < sizeof(header) || offset > game.bytes || game.bytes - offset < 0x840)
            return NdsInvalid;
        const auto count = std::min<Bytes>(0x23C0, game.bytes - offset);
        std::vector<std::uint8_t> data(count);
        if (std::fseek(f.get(), long(offset), SEEK_SET) ||
            std::fread(data.data(), 1, data.size(), f.get()) != data.size()) return NdsUnreadable;
        if (!decodeBanner(banner, data.data(), data.size())) return NdsInvalid;
        game.animated = bool(banner.animation);
        // Keep only the declared banner, never unrelated bytes that follow it.
        const auto version = data[0] | (unsigned(data[1]) << 8);
        const auto used = game.animated ? 0x23C0 : version == 1 ? 0x840 :
                          version == 2 ? 0x940 : 0xA40;
        data.resize(used);
        game.banner = std::move(data);
    }

    auto base = game.path.substr(game.path.rfind('/') + 1);
    base.resize(base.size() - 4);
    game.french = banner.name.empty() ? base : banner.name;
    game.english = banner.english.empty() ? game.french : banner.english;
    game.icon = std::move(banner.icon);
    return 0;
}

} // namespace

Id shortcutId(const NdsGame& game) {
    // Match NDSForwarder by keeping a real DS game code. Some homebrew
    // uses blanks, #### or a shared placeholder instead of a unique code.
    std::string code(game.header.begin() + 12, game.header.begin() + 16);
    const auto valid = [](char c) {
        return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    };
    if (!std::all_of(code.begin(), code.end(), valid) || code == "HBRW" ||
        code == "PASS" || code == "NDSH" || code == "0000" || code == "AAAA") {
        std::uint32_t hash = 2166136261u;
        for (unsigned char c : game.path) {
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            hash = (hash ^ c) * 16777619u;
        }
        constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
        for (char& c : code) {
            c = alphabet[hash % 36];
            hash /= 36;
        }
    }
    std::uint32_t low = 0;
    for (unsigned char c : code) low = (low << 8) | c;
    return DsiWarePrefix | low;
}

bool validNdsPath(const std::string& path) {
    return validPath(path) && ndsExtension(path.substr(path.rfind('/') + 1));
}

Error SdForwarders::list(const std::string& folder, std::vector<NdsEntry>& entries) const {
    entries.clear();
    if (!validPath(folder)) return NdsPathInvalid;
    const auto current = root + folder;
    auto* directory = opendir(current.c_str());
    if (!directory) return NdsUnreadable;
    Error error = 0;
    for (;;) {
        errno = 0;
        auto* entry = readdir(directory);
        if (!entry) {
            if (errno && errno != ENOENT) error = NdsUnreadable;
            break;
        }
        const std::string name = entry->d_name;
        if (name.empty() || name.front() == '.') continue;
        bool dir = false, needStat = true;
#ifdef DT_DIR
        dir = entry->d_type == DT_DIR;
        needStat = entry->d_type == DT_UNKNOWN;
        if (!needStat && !dir && entry->d_type != DT_REG) continue;
#endif
        if (needStat) {
            struct stat s{};
            const auto path = current + (folder == "/" ? "" : "/") + name;
            if (stat(path.c_str(), &s)) continue;
            dir = S_ISDIR(s.st_mode);
            if (!dir && !S_ISREG(s.st_mode)) continue;
        }
        if (!dir && !ndsExtension(name)) continue;
        if (entries.size() == 4096) { error = NdsTooMany; break; }
        entries.push_back({name, dir});
    }
    closedir(directory);
    if (error) { entries.clear(); return error; }
    std::sort(entries.begin(), entries.end(), [](const NdsEntry& a, const NdsEntry& b) {
        if (a.directory != b.directory) return a.directory;
        return a.name < b.name;
    });
    return 0;
}

Error SdForwarders::available(Id id) const {
    const Key target{id, Medium::Nand};
    if (kindOf(target) != Kind::Dsi || !install) return ProtectedTitle;
    // Even when the 3DSX host is unknown, the only possible target is
    // a new user DSiWare ID. Existing titles remain read-only in that case.
    const auto running = device.runningProgram();
    if (running && related(id, running)) return NdsIdTaken;
    for (auto medium : {Medium::SD, Medium::Nand}) {
        std::vector<Id> ids;
        if (auto err = device.list(medium, ids)) return err;
        if (ids.size() > MaxTitles) return InvalidInventory;
        std::sort(ids.begin(), ids.end());
        if ((!ids.empty() && !ids.front()) || std::adjacent_find(ids.begin(), ids.end()) != ids.end())
            return InvalidInventory;
        if (std::binary_search(ids.begin(), ids.end(), id)) return NdsIdTaken;
    }
    const auto space = device.space(Tab::Twl);
    if (space.valid() && space.available < launcher.size) return NdsNoSpace;
    return 0;
}

Error SdForwarders::inspect(const std::string& path, NdsGame& game) const {
    if (!validNdsPath(path)) return NdsPathInvalid;
    NdsGame candidate;
    candidate.path = path;
    if (auto error = readGame(root + path, candidate)) return error;
    candidate.id = shortcutId(candidate);
    if (auto error = available(candidate.id)) return error;
    if (auto error = planSetup(candidate.setupBytes)) return error;
    game = std::move(candidate);
    return 0;
}

Error SdForwarders::create(const NdsGame& game) const {
    NdsGame current;
    if (auto error = inspect(game.path, current)) return error;
    if (game.id != current.id || game.bytes != current.bytes ||
        game.header != current.header || game.banner != current.banner) return NdsChanged;

    Package package;
    if (!buildShortcut(launcher, current, package)) return NdsNoTemplate;
    if (current.setupBytes) {
        if (auto error = prepareSd()) return error;
        // The SD setup can take several seconds. Check the target again.
        if (auto error = available(current.id)) return error;
    }
    const Key target{current.id, Medium::Nand};
    if (!matchesShortcut(target, package)) return ProtectedTitle;
    return install(target, package);
}

} // namespace octet
