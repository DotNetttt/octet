#pragma once

#include "library.hpp"
#include <utility>

namespace octet {

constexpr Error NdsUnreadable = 0x0C7E0101;
constexpr Error NdsInvalid = 0x0C7E0102;
constexpr Error NdsPathInvalid = 0x0C7E0103;
constexpr Error NdsIdTaken = 0x0C7E0104;
constexpr Error NdsMissingData = 0x0C7E0105;
constexpr Error NdsNoSpace = 0x0C7E0106;
constexpr Error NdsWriteFailed = 0x0C7E0107;
constexpr Error NdsNoTemplate = 0x0C7E0108;
constexpr Error NdsTooMany = 0x0C7E0109;
constexpr Error NdsChanged = 0x0C7E010A;
constexpr Error NdsInvalidFile = 0x0C7E010B;
constexpr Error NdsSdFull = 0x0C7E010C;

// The SD template stores the path after its built-in "sd:/" prefix.
constexpr unsigned NdsPathBytes = 252;
constexpr Id DsiWarePrefix = 0x0004800400000000ULL;
using Package = std::vector<std::uint8_t>;

struct NdsEntry {
    std::string name;
    bool directory = false;
};

struct NdsGame {
    std::string path; // Absolute, relative to the SD root, e.g. /roms/nds/demo.nds.
    std::string french, english;
    std::shared_ptr<Icon> icon;
    std::array<std::uint8_t, 18> header{}; // DS title, game code and maker.
    std::vector<std::uint8_t> banner;
    bool animated = false;
    Id id = 0;
    Bytes bytes = 0;
    Bytes setupBytes = 0;
    const std::string& name(Locale lang) const { return lang.en() ? english : french; }
};

enum class ForwardStep { Files, Confirm, Writing, Result };
constexpr unsigned FilesPerPage = 6;
constexpr int FilesTop = 34, FileRow = 28;

struct ForwardPanel {
    std::string folder;
    std::vector<NdsEntry> files;
    NdsGame game;
    ForwardStep step = ForwardStep::Files;
    unsigned cursor = 0;
    Error error = 0;
    bool changed = false;
    unsigned first() const { return cursor / FilesPerPage * FilesPerPage; }
};

struct LauncherImage {
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;
};

Id shortcutId(const NdsGame& game);
bool validNdsPath(const std::string& path);
bool buildShortcut(LauncherImage image, const NdsGame& game, Package& output);
bool matchesShortcut(Key target, const Package& package);
std::string forwardError(Error error, Locale tr);

// Tests use a private directory and a recording installer. On the console
// only our embedded DSiWare application can reach the installer.
class SdForwarders {
public:
    using Installer = Error (*)(Key target, const Package&);
    SdForwarders(Service& service, std::string sd, std::string assets,
                 LauncherImage image, Installer installer)
        : device(service), root(std::move(sd)), romfs(std::move(assets)),
          launcher(image), install(installer) {}
    Error list(const std::string& folder, std::vector<NdsEntry>& entries) const;
    Error inspect(const std::string& path, NdsGame& game) const;
    Error create(const NdsGame& game) const;
private:
    Service& device;
    std::string root, romfs;
    LauncherImage launcher;
    Installer install;
    Error available(Id id) const;
    Error planSetup(Bytes& needed) const;
    Error prepareSd() const;
};

} // namespace octet
