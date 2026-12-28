#pragma once

#include "library.hpp"
#include <utility>

namespace octet {

constexpr Error NdsUnreadable = 0x0C7E0101;
constexpr Error NdsInvalid = 0x0C7E0102;
constexpr Error NdsPathInvalid = 0x0C7E0103;
constexpr Error NdsIdTaken = 0x0C7E0104;
constexpr Error NdsNoLoader = 0x0C7E0105;
constexpr Error NdsOutputExists = 0x0C7E0106;
constexpr Error NdsWriteFailed = 0x0C7E0107;
constexpr Error NdsNoTemplate = 0x0C7E0108;
constexpr Error NdsTooMany = 0x0C7E0109;
constexpr Error NdsChanged = 0x0C7E010A;

struct NdsEntry {
    std::string name;
    bool directory = false;
};

struct NdsGame {
    std::string path; // Absolute, relative to the SD root, e.g. /roms/nds/demo.nds.
    std::string french, english;
    std::shared_ptr<Icon> icon;
    Id id = 0;
    Bytes bytes = 0;
    bool loaderReady = false;
    bool exported = false;
    const std::string& name(Locale lang) const { return lang.en() ? english : french; }
    std::string output() const { return "/cias/Octet-" + idText(id) + ".cia"; }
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
    bool install = false;
    bool changed = false;
    unsigned first() const { return cursor / FilesPerPage * FilesPerPage; }
};

using Package = std::vector<std::uint8_t>;
struct LauncherImage {
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;
};

Id shortcutId(const std::string& path);
bool validNdsPath(const std::string& path);
bool buildShortcut(LauncherImage image, const NdsGame& game, Package& output);
std::string forwardError(Error error, Locale tr);

// Tests use a private directory and a recording installer. On the console
// only the embedded launcher is accepted as input to the SD installer.
class SdForwarders {
public:
    using Installer = Error (*)(const Package&);
    SdForwarders(Service& service, std::string sd, LauncherImage image, Installer installer)
        : device(service), root(std::move(sd)), launcher(image), install(installer) {}
    Error list(const std::string& folder, std::vector<NdsEntry>& entries) const;
    Error inspect(const std::string& path, NdsGame& game) const;
    Error create(const NdsGame& game, bool direct) const;
private:
    Service& device;
    std::string root;
    LauncherImage launcher;
    Installer install;
    Error available(Id id, bool& hasBootstrap) const;
    Error writeCia(const std::string& path, const Package& package) const;
};

} // namespace octet
