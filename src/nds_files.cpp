#include "forwarder.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <iterator>
#include <sys/stat.h>
#include <unistd.h>

namespace octet {
namespace {

// These are the only paths Octet provisions. No game, save, or existing
// configuration is ever used as an output file.
constexpr const char* Bootstrap[] = {
    "/_nds/nds-bootstrap-release.nds",
    "/_nds/nds-bootstrap-hb-release.nds",
};
constexpr const char* Forwarder = "/_nds/ntr-forwarder/sdcard.nds";
constexpr const char* Defaults[] = {
    "/_nds/nds-bootstrap.ini",
    "/_nds/ntr_forwarder.ini",
};
constexpr const char* Version = "/_nds/release-bootstrap.ver";

struct PendingFile {
    std::string source, destination;
    Bytes size;
};

Error pendingFiles(const std::string& sd, const std::string& romfs,
                   std::vector<PendingFile>& pending) {
    auto addIfMissing = [&](const char* path, bool program) -> Error {
        const auto dest = sd + path;
        struct stat s{};
        if (!stat(dest.c_str(), &s)) {
            if (!S_ISREG(s.st_mode) || (program && s.st_size < 0x160)) return NdsInvalidFile;
            return 0;
        }
        if (errno != ENOENT) return NdsUnreadable;
        const auto source = romfs + path;
        if (stat(source.c_str(), &s) || !S_ISREG(s.st_mode) || s.st_size < (program ? 0x160 : 1))
            return NdsMissingData;
        pending.push_back({source, dest, Bytes(s.st_size)});
        return 0;
    };

    for (const auto* path : Bootstrap)
        if (auto error = addIfMissing(path, true)) return error;
    // Never label a pre-existing nds-bootstrap installation as our version.
    const bool fresh = pending.size() == std::size(Bootstrap);
    if (auto error = addIfMissing(Forwarder, true)) return error;
    for (const auto* path : Defaults)
        if (auto error = addIfMissing(path, false)) return error;
    return fresh ? addIfMissing(Version, false) : 0;
}

Error copyNewFile(const PendingFile& file) {
    // Stage alongside the final file. A failed copy must not look like a
    // usable loader on the next launch.
    const auto temp = file.destination + ".octet-part";
    auto* input = std::fopen(file.source.c_str(), "rb");
    if (!input) return NdsMissingData;
    const int fd = open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (fd < 0) {
        std::fclose(input);
        return NdsWriteFailed;
    }

    std::vector<std::uint8_t> chunk(32 * 1024);
    Bytes copied = 0;
    while (copied < file.size) {
        const auto count = std::min<Bytes>(file.size - copied, chunk.size());
        if (std::fread(chunk.data(), 1, count, input) != count) break;
        const auto written = write(fd, chunk.data(), count);
        if (written < 0 || Bytes(written) != count) break;
        copied += count;
    }
    const bool inputOk = std::fclose(input) == 0;
    const bool outputOk = close(fd) == 0;
    struct stat s{};
    if (inputOk && outputOk && copied == file.size &&
        stat(file.destination.c_str(), &s) != 0 && errno == ENOENT &&
        !std::rename(temp.c_str(), file.destination.c_str())) return 0;
    std::remove(temp.c_str()); // Only our exclusively created staging file.
    return NdsWriteFailed;
}

} // namespace

Error SdForwarders::planSetup(Bytes& needed) const {
    std::vector<PendingFile> pending;
    if (auto error = pendingFiles(root, romfs, pending)) return error;
    needed = 0;
    for (const auto& file : pending) needed += file.size;
    if (needed) {
        const auto sd = device.space(Tab::Ctr);
        if (sd.valid() && sd.available < needed) return NdsSdFull;
    }
    return 0;
}

Error SdForwarders::prepareSd() const {
    std::vector<PendingFile> pending;
    if (auto error = pendingFiles(root, romfs, pending)) return error;
    for (auto path : {"/_nds", "/_nds/ntr-forwarder"}) {
        const auto dir = root + path;
        if (mkdir(dir.c_str(), 0777) && errno != EEXIST) return NdsWriteFailed;
    }
    for (const auto& file : pending)
        if (auto error = copyNewFile(file)) return error;
    return 0;
}

} // namespace octet
