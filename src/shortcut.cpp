#include "forwarder.hpp"
#include "nds.h"
#include "../third_party/sha-2/sha-256.h"
#include <algorithm>
#include <cstring>

namespace octet {
namespace {

using Byte = std::uint8_t;
constexpr Id TemplateId = 0x000400000DFEBA00ULL;
constexpr std::size_t SmdhSize = 0x36C0;
constexpr std::size_t Sector = 0x200;

std::size_t aligned(std::size_t n) { return (n + 63) & ~std::size_t(63); }

std::uint32_t read32(const Byte* p) {
    return p[0] | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) |
           (std::uint32_t(p[3]) << 24);
}

void write16(Byte* dest, unsigned value) {
    dest[0] = Byte(value);
    dest[1] = Byte(value >> 8);
}

void writeId(Byte* dest, Id value, bool bigEndian) {
    for (unsigned i = 0; i < 8; ++i)
        dest[bigEndian ? 7-i : i] = Byte(value >> (i * 8));
}

void writeName(Byte* dest, unsigned capacity, const std::string& text) {
    std::memset(dest, 0, capacity * 2);
    std::size_t pos = 0;
    unsigned n = 0;
    while (pos < text.size() && n + 1 < capacity) {
        auto cp = nextCodepoint(text, pos);
        if (cp < 32) cp = ' ';
        if (cp > 0xFFFF) {
            if (n + 2 >= capacity) break;
            cp -= 0x10000;
            write16(dest + 2 * n++, 0xD800 + (cp >> 10));
            cp = 0xDC00 + (cp & 1023);
        }
        write16(dest + 2 * n++, cp);
    }
}

void writeIcon(Byte* dest, unsigned side, const Icon& image) {
    // Match the tiled RGB565 layout read by decodeSmdh().
    constexpr unsigned spread[] = {0, 1, 4, 5, 16, 17, 20, 21};
    for (unsigned y = 0; y < side; ++y) {
        for (unsigned x = 0; x < side; ++x) {
            const unsigned tile = (y / 8) * (side / 8) + x / 8;
            const unsigned pixel = tile * 64 + spread[x % 8] + 2 * spread[y % 8];
            const unsigned row = y * IconSide / side, col = x * IconSide / side;
            write16(dest + pixel * 2, image.pixels[row * IconSide + col]);
        }
    }
}

void writeSmdh(Byte* icon, const NdsGame& game) {
    for (unsigned i = 0; i < 16; ++i) {
        auto* names = icon + 8 + i * 0x200;
        const auto& text = i == 2 ? game.french : game.english;
        writeName(names, 64, text);
        writeName(names + 0x80, 128, text);
        writeName(names + 0x180, 64, "Octet NDS");
    }
    if (!game.icon) return; // Keep Octet's artwork for bannerless homebrew.
    writeIcon(icon + 0x2040, 24, *game.icon);
    writeIcon(icon + 0x24C0, 48, *game.icon);
}

struct File {
    Byte* data = nullptr;
    std::size_t size = 0;
    Byte* checksum = nullptr;
};

File findFile(Byte* fs, std::size_t length, const char* name) {
    for (unsigned i = 0; i < 10; ++i) {
        auto* entry = fs + i * 16;
        if (std::strncmp(reinterpret_cast<const char*>(entry), name, 8)) continue;
        const auto offset = read32(entry + 8), size = read32(entry + 12);
        if (offset > length - Sector || size > length - Sector - offset) return {};
        return {fs + Sector + offset, size, fs + Sector - (i + 1) * 32};
    }
    return {};
}

// A single, uncompressed homebrew application built from forwarder/launcher.c.
// Only our own build-time resource is used. There is no CIA importer.
bool personalize(Package& package, const NdsGame& game) {
    auto* cia = package.data();
    const auto length = package.size();
    if (length < 0x4000 || read32(cia) != 0x2020 || read32(cia + 8) != 0xA00 ||
        read32(cia + 12) != 0x350 || read32(cia + 16) != 0xB34 ||
        read32(cia + 20) != 0x400 + SmdhSize || read32(cia + 28) != 0) return false;
    const auto ticket = aligned(0x2020) + aligned(0xA00);
    const auto tmd = ticket + aligned(0x350);
    const auto start = tmd + aligned(0xB34);
    const auto size = read32(cia + 24);
    if (size < 0xC00 || size > length || start + aligned(size) + 0x400 + SmdhSize != length)
        return false;

    auto* app = cia + start;
    auto* meta = app + aligned(size) + 0x400;
    Byte original[8];
    writeId(original, TemplateId, false);
    if (std::memcmp(app + 0x100, "NCCH", 4) || std::memcmp(app + 0x118, original, 8) ||
        std::memcmp(app + 0x150, "CTR-H-ONDF", 10) || std::memcmp(meta, "SMDH", 4) ||
        read32(app + 0x1A8) != 1) return false;
    const auto base = read32(app + 0x1A0), sectors = read32(app + 0x1A4);
    if (base < 5 || base >= size / Sector || !sectors || sectors > size / Sector - base)
        return false;
    auto* fs = app + base * Sector;
    auto code = findFile(fs, sectors * Sector, ".code");
    auto icon = findFile(fs, sectors * Sector, "icon");
    if (code.size < OCTET_PATH_BYTES || icon.size != SmdhSize ||
        std::memcmp(icon.data, "SMDH", 4)) return false;

    constexpr char marker[] = OCTET_PATH_MARKER;
    auto* end = code.data + code.size;
    auto* slot = std::search(code.data, end, marker, marker + sizeof(marker));
    if (end - slot < OCTET_PATH_BYTES ||
        !std::all_of(slot + sizeof(marker), slot + OCTET_PATH_BYTES, [](Byte b) { return !b; }))
        return false;
    std::memset(slot, 0, OCTET_PATH_BYTES);
    std::memcpy(slot, game.path.data(), game.path.size());
    writeSmdh(icon.data, game);
    std::memcpy(meta, icon.data, icon.size);

    writeId(cia + ticket + 0x1DC, game.id, true);
    writeId(cia + tmd + 0x18C, game.id, true);
    // Partition, program, jump target, local capabilities and descriptor.
    for (auto offset : {0x108, 0x118, 0x3C8, 0x400, 0x800}) {
        if (std::memcmp(app + offset, original, 8)) return false;
        writeId(app + offset, game.id, false);
    }

    // File checksums, followed by their containing sections, inside out.
    calc_sha_256(code.checksum, code.data, code.size);
    calc_sha_256(icon.checksum, icon.data, icon.size);
    calc_sha_256(app + 0x160, app + 0x200, 0x400);
    calc_sha_256(app + 0x1C0, fs, Sector);
    calc_sha_256(cia + tmd + 0xB14, app, size);
    calc_sha_256(cia + tmd + 0x208, cia + tmd + 0xB04, 0x30);
    calc_sha_256(cia + tmd + 0x1E4, cia + tmd + 0x204, 0x900);
    return true;
}

} // namespace

bool buildShortcut(LauncherImage image, const NdsGame& game, Package& output) {
    output.clear();
    if (!image.data || !image.size || image.size > 2 * 1024 * 1024 ||
        !validNdsPath(game.path) || game.id != shortcutId(game.path)) return false;
    output.assign(image.data, image.data + image.size);
    if (personalize(output, game)) return true;
    output.clear();
    return false;
}

} // namespace octet
