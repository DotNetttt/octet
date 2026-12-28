#include "forwarder.hpp"
#include "nds.h"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace octet {
namespace {

bool validPath(const std::string& path) {
    // YANBF hands "sd:" + the chosen path to the DS loader as a single line.
    if (path.empty() || path.front() != '/' || path.size() + 3 >= OCTET_PATH_BYTES ||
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
    }

    auto base = game.path.substr(game.path.rfind('/') + 1);
    base.resize(base.size() - 4);
    game.french = banner.name.empty() ? base : banner.name;
    game.english = banner.english.empty() ? game.french : banner.english;
    game.icon = std::move(banner.icon);
    return 0;
}

bool sameGame(const NdsGame& a, const NdsGame& b) {
    return a.id == b.id && a.bytes == b.bytes && a.french == b.french &&
           a.english == b.english && bool(a.icon) == bool(b.icon) &&
           (!a.icon || a.icon->pixels == b.icon->pixels);
}

} // namespace

Id shortcutId(const std::string& path) {
    // Use the entire SD path so games in different folders can share a name.
    // The result is a candidate only. Always check both media for conflicts.
    std::uint32_t hash = 2166136261u;
    for (unsigned char c : path) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        hash = (hash ^ c) * 16777619u;
    }
    const Id unique = 0x80000u | (hash & 0x3FFFFu);
    return 0x0004000000000000ULL | (unique << 8);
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

Error SdForwarders::available(Id id, bool& hasBootstrap) const {
    hasBootstrap = false;
    const auto running = device.runningProgram();
    if (running && related(id, running)) return NdsIdTaken;
    for (auto medium : {Medium::SD, Medium::Nand}) {
        std::vector<Id> ids;
        if (auto err = device.list(medium, ids)) return err;
        if (ids.size() > MaxTitles) return InvalidInventory;
        std::sort(ids.begin(), ids.end());
        if ((!ids.empty() && !ids.front()) || std::adjacent_find(ids.begin(), ids.end()) != ids.end())
            return InvalidInventory;
        for (auto other : ids) {
            if (related(id, other)) return NdsIdTaken;
            if (medium == Medium::Nand && other == YANBF_BOOTSTRAP_ID) hasBootstrap = true;
        }
    }
    return 0;
}

Error SdForwarders::inspect(const std::string& path, NdsGame& game) const {
    if (!validNdsPath(path)) return NdsPathInvalid;
    NdsGame candidate;
    candidate.path = path;
    candidate.id = shortcutId(path);
    if (auto error = readGame(root + path, candidate)) return error;
    bool bootstrap = false;
    if (auto error = available(candidate.id, bootstrap)) return error;
    struct stat s{};
    candidate.loaderReady = bootstrap && install && device.runningProgram() &&
                            !stat((root + YANBF_LOADER).c_str(), &s) &&
                            S_ISREG(s.st_mode) && s.st_size > 0;
    candidate.exported = !stat((root + candidate.output()).c_str(), &s);
    game = std::move(candidate);
    return 0;
}

Error SdForwarders::writeCia(const std::string& path, const Package& package) const {
    if (mkdir((root + "/cias").c_str(), 0777) && errno != EEXIST) return NdsWriteFailed;
    const auto file = root + path;
    int fd = open(file.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (fd < 0) return errno == EEXIST ? NdsOutputExists : NdsWriteFailed;
    std::size_t done = 0;
    while (done < package.size()) {
        auto n = write(fd, package.data() + done, package.size() - done);
        if (n <= 0) break;
        done += std::size_t(n);
    }
    if (close(fd) || done != package.size()) {
        std::remove(file.c_str()); // Only the incomplete file we just created.
        return NdsWriteFailed;
    }
    return 0;
}

Error SdForwarders::create(const NdsGame& game, bool direct) const {
    // Re-open the source and recheck installed IDs after confirmation.
    NdsGame current;
    if (auto error = inspect(game.path, current)) return error;
    if (!sameGame(game, current)) return NdsChanged;
    if (direct && !current.loaderReady) return NdsNoLoader;
    if (!direct && current.exported) return NdsOutputExists;
    Package package;
    if (!buildShortcut(launcher, current, package)) return NdsNoTemplate;
    if (direct) return install(package);
    return writeCia(current.output(), package);
}

} // namespace octet
