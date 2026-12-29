#include "console.hpp"
#include <3ds.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

namespace octet {
namespace {

extern "C" const std::uint8_t octet_shortcut[];
extern "C" const std::uint32_t octet_shortcut_size;

constexpr char ConfigFile[] = "sdmc:/3ds/Octet/options.cfg";
FS_MediaType media(Medium medium) {
    return medium == Medium::SD ? MEDIATYPE_SD : MEDIATYPE_NAND;
}

Error errorCode(Result result) {
    return R_FAILED(result) ? Error(result) : 0;
}

Error installShortcut(Key target, const Package& package) {
    // AM stores DSiWare in the TWL partition. Accept only the reviewed
    // 00048004 application and never use the overwrite or system installer.
    if (!matchesShortcut(target, package)) return ProtectedTitle;
    Handle handle = 0;
    if (auto err = errorCode(AM_StartCiaInstall(MEDIATYPE_NAND, &handle))) return err;
    std::size_t offset = 0;
    while (offset < package.size()) {
        u32 written = 0;
        const u32 chunk = std::min<std::size_t>(64 * 1024, package.size() - offset);
        auto error = errorCode(FSFILE_Write(handle, &written, offset, package.data() + offset,
                                            chunk, 0));
        if (error || written != chunk) {
            AM_CancelCIAInstall(handle);
            return error ? error : NdsWriteFailed;
        }
        offset += written;
    }
    return errorCode(AM_FinishCiaInstall(handle));
}

} // namespace

ConsoleService::ConsoleService()
    : initError(errorCode(amInit())),
      sd(*this, "sdmc:", "romfs:", {octet_shortcut, octet_shortcut_size}, installShortcut) {}

ConsoleService::~ConsoleService() {
    if (romfsReady) romfsExit();
    if (!initError) amExit();
}

SdForwarders* ConsoleService::forwarders() {
    // Keep the title manager's startup independent of the bundled DS files.
    if (!romfsReady) romfsReady = R_SUCCEEDED(romfsInit());
    return &sd;
}

Language ConsoleService::systemLanguage() {
    if (R_FAILED(cfguInit())) return Language::English;
    u8 code = CFG_LANGUAGE_EN;
    Result result = CFGU_GetSystemLanguage(&code);
    cfguExit();
    return R_SUCCEEDED(result) && code == CFG_LANGUAGE_FR ? Language::French : Language::English;
}

Id ConsoleService::runningProgram() {
    u64 program = 0;
    if (R_SUCCEEDED(APT_GetProgramID(&program)) && program) return program;
    u32 pid = 0;
    FS_ProgramInfo info{};
    if (R_SUCCEEDED(svcGetProcessId(&pid, CUR_PROCESS_HANDLE)) &&
        R_SUCCEEDED(FSUSER_GetProgramLaunchInfo(&info, pid))) return info.programId;
    return 0;
}

Space ConsoleService::space(Tab tab) {
    if (tab == Tab::Twl) {
        // Only AM knows the quota dedicated to DSiWare. The general FS
        // partition counter may include the rest of the virtual NAND.
        AM_TWLPartitionInfo info{};
        if (initError || R_FAILED(AM_GetTWLPartitionInfo(&info))) return {};
        return {info.titlesCapacity, info.titlesFreeSpace};
    }
    FS_ArchiveResource res{};
    if (R_FAILED(FSUSER_GetSdmcArchiveResource(&res))) return {};
    return {Bytes(res.clusterSize) * res.totalClusters, Bytes(res.clusterSize) * res.freeClusters};
}

Error ConsoleService::list(Medium medium, std::vector<Id>& ids) {
    ids.clear();
    if (initError) initError = errorCode(amInit());
    if (initError) return initError;
    if (medium == Medium::SD) {
        bool detected = false;
        if (R_SUCCEEDED(FSUSER_IsSdmcDetected(&detected)) && !detected) return NoSD;
    }
    const auto m = media(medium);
    u32 count = 0, actual = 0;
    if (auto err = errorCode(AM_GetTitleCount(m, &count))) return err;
    if (!count) return 0;
    if (count > MaxTitles) return InvalidInventory;
    ids.resize(count);
    if (auto err = errorCode(AM_GetTitleList(&actual, m, count, ids.data()))) return err;
    if (actual != count) return InvalidInventory;
    return 0;
}

Error ConsoleService::lookup(Key key, Stamp& stamp) {
    if (initError) return initError;
    AM_TitleInfo info{};
    if (auto err = errorCode(AM_GetTitleInfo(media(key.medium), 1, &key.id, &info))) return err;
    stamp = {{info.titleID, key.medium}, info.size, info.titleType, info.version};
    return validStamp(key, stamp) ? 0 : InvalidInfo;
}

Error ConsoleService::lookupMany(Medium medium, const Id* ids, unsigned count, Stamp* out) {
    if (initError) return initError;
    if (!count || count > ScanBlock) return InvalidInventory;
    AM_TitleInfo infos[ScanBlock]{};
    u64 input[ScanBlock];
    for (unsigned i = 0; i < count; ++i) input[i] = ids[i];
    if (auto err = errorCode(AM_GetTitleInfo(media(medium), count, input, infos))) return err;
    for (unsigned i = 0; i < count; ++i) {
        const auto& info = infos[i];
        out[i] = {{info.titleID, medium}, info.size, info.titleType, info.version};
    }
    return 0;
}

bool ConsoleService::readIcon(Title& title) {
    // All access here is read-only. Keep the 14 KiB scratch space off the 3DS stack.
    alignas(8) static u8 data[0x36C0];
    const auto key = title.stamp.key;
    const auto m = media(key.medium);
    if (tabOf(key.id) == Tab::Twl) {
        std::memset(data, 0, 0x23C0);
        if (R_FAILED(FSUSER_GetLegacyBannerData(m, key.id, data))) return false;
        return decodeBanner(title, data, 0x23C0);
    }
    const u32 high = key.id >> 32;
    if (high != 0x00040000 && high != 0x00040002 && high != 0x0004000E &&
        high != 0x00040010 && high != 0x00040030 && high != 0x00040001) return false;

    const u32 archive[] = {u32(key.id), high, u32(m), 0};
    // Content 0, ExeFS system menu data, file "icon".
    const u32 icon[] = {0, 0, 2, 0x6E6F6369, 0};
    const FS_Path location{PATH_BINARY, sizeof(archive), archive};
    const FS_Path path{PATH_BINARY, sizeof(icon), icon};
    Handle file = 0;
    if (R_FAILED(FSUSER_OpenFileDirectly(&file, ARCHIVE_SAVEDATA_AND_CONTENT,
                                         location, path, FS_OPEN_READ, 0))) return false;
    u32 length = 0;
    Result result = FSFILE_Read(file, &length, 0, data, sizeof(data));
    FSFILE_Close(file);
    return R_SUCCEEDED(result) && length == sizeof(data) && decodeSmdh(title, data, length);
}

void ConsoleService::metadata(Title& title) {
    readIcon(title);
    auto key = title.stamp.key;
    auto kind = kindOf(key);
    if (!title.name.empty() || kind == Kind::Update || kind == Kind::Dlc ||
        tabOf(key.id) == Tab::Twl) return;
    char code[17]{};
    if (R_FAILED(AM_GetTitleProductCode(media(key.medium), key.id, code))) return;
    for (unsigned i = 0; i < 16 && code[i]; ++i) {
        if (code[i] < 32 || code[i] > 126) return;
    }
    if (code[0]) title.name = code;
}

Error ConsoleService::removeUserTitle(Key key) {
    if (initError) return initError;
    if (!removable(key, runningProgram())) return ProtectedTitle;
    // Never retry a rejected ordinary deletion with the more powerful command.
    return errorCode(AM_DeleteUserTitle(media(key.medium), key.id));
}

Error ConsoleService::removeSystemTitle(Key key) {
    if (initError) return initError;
    if (!systemRemovable(key, runningProgram())) return ProtectedTitle;
    return errorCode(AM_DeleteTitle(MEDIATYPE_NAND, key.id));
}

Options ConsoleService::load() const {
    FILE* f = std::fopen(ConfigFile, "rb");
    if (!f) return {};
    char data[12];
    auto len = std::fread(data, 1, sizeof(data), f);
    bool ok = !std::ferror(f);
    std::fclose(f);
    return ok ? decodeOptions(std::string(data, len)) : Options{};
}

bool ConsoleService::save(const Options& options) {
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/Octet", 0777);
    FILE* f = std::fopen(ConfigFile, "wb");
    if (!f) return false;
    auto data = encodeOptions(options);
    bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
    return std::fclose(f) == 0 && ok;
}

} // namespace octet
