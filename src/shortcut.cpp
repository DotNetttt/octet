#include "forwarder.hpp"
#include "../third_party/sha-2/sha-256.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>

namespace octet {
namespace {

using Byte = std::uint8_t;

// Fixed layout produced by makerom -srl for the bundled SD template.
// The application never imports an external CIA or a user-supplied template.
constexpr std::size_t Ticket = 0x2A40;
constexpr std::size_t Tmd = 0x2DC0;
constexpr std::size_t Content = 0x3900;
constexpr std::size_t SrlSize = 0x2EE00;
constexpr std::size_t PackageSize = Content + SrlSize;

// NDSForwarder sdcard.fwd v30 and the DSi extended header.
constexpr std::size_t PathOffset = 0x1D6A4;
constexpr std::size_t BannerOffset = 0x2CA00;
constexpr std::size_t BannerSize = 0x23C0;
constexpr std::size_t DsiTitleId = 0x230;
constexpr std::size_t HeaderCrc = 0x15E;
constexpr std::size_t TicketId = Ticket + 0x1DC;
constexpr std::size_t TmdId = Tmd + 0x18C;
constexpr std::size_t ContentCount = Tmd + 0x1DE;
constexpr std::size_t ContentRecord = Tmd + 0xB04;
constexpr std::size_t ContentDigest = ContentRecord + 0x10;
static_assert(BannerOffset + BannerSize <= SrlSize);
static_assert(PathOffset + NdsPathBytes < BannerOffset);

void put16(Byte* dest, unsigned value) {
    dest[0] = Byte(value);
    dest[1] = Byte(value >> 8);
}

void putBigEndian(Byte* dest, std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) dest[7 - i] = Byte(value >> (8 * i));
}

std::uint16_t crc16(const Byte* data, std::size_t size) {
    std::uint16_t crc = 0xFFFF;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xA001 : 0);
    }
    return crc;
}

void fallbackTitle(Byte* dest, const std::string& text) {
    std::size_t pos = 0;
    unsigned units = 0;
    while (pos < text.size() && units < 127) {
        auto cp = nextCodepoint(text, pos);
        if (cp > 0xFFFF) {
            if (units + 2 >= 128) break;
            cp -= 0x10000;
            put16(dest + 2 * units++, 0xD800 + (cp >> 10));
            cp = 0xDC00 + (cp & 1023);
        }
        put16(dest + 2 * units++, cp);
    }
}

// Plain homebrew can have no banner. Supply an indexed Octet icon instead.
void fallbackIcon(Byte* banner) {
    const unsigned palette[] = {0, 0x1CE2, 0x7DE8, 0x66E3, 0x6BCA};
    for (unsigned i = 0; i < std::size(palette); ++i) put16(banner + 0x220 + i * 2, palette[i]);
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
            unsigned pixel = 1;
            for (int layer = 0; layer < 3; ++layer) {
                const int radius = std::abs(x - 16) + 2 * std::abs(y - (22 - layer * 6));
                if (radius <= 14) pixel = layer == 2 && radius < 5 ? 1 : layer + 2;
            }
            const int tile = (y / 8) * 4 + x / 8;
            banner[0x20 + tile * 32 + (y % 8) * 4 + (x % 8) / 2] |= Byte(pixel << (4 * (x % 2)));
        }
    }
}

void writeBanner(Byte* banner, const NdsGame& game) {
    std::memset(banner, 0, BannerSize);
    put16(banner, 0x103);
    const auto& original = game.banner;
    if (game.icon && original.size() >= 0x240)
        std::copy_n(original.data() + 0x20, 0x220, banner + 0x20);
    else fallbackIcon(banner);

    for (unsigned lang = 0; lang < 8; ++lang) {
        const auto offset = 0x240 + lang * 256;
        if (original.size() >= offset + 256 && (original[offset] || original[offset + 1]))
            std::copy_n(original.data() + offset, 254, banner + offset);
        else fallbackTitle(banner + offset, lang == 2 ? game.french : game.english);
    }

    if (game.animated && original.size() == BannerSize) {
        std::copy_n(original.data() + 0x1240, 0x1180, banner + 0x1240);
    } else {
        for (unsigned i = 0; i < 8; ++i) {
            std::copy_n(banner + 0x20, 512, banner + 0x1240 + i * 512);
            std::copy_n(banner + 0x220, 32, banner + 0x2240 + i * 32);
        }
        put16(banner + 0x2340, 1); // Frame zero, followed by the stop token.
    }
    for (unsigned i = 0; i < 3; ++i)
        put16(banner + 2 + i * 2, crc16(banner + 0x20, 0x820 + i * 256));
    put16(banner + 8, crc16(banner + 0x1240, 0x1180));
}

void fillLauncher(Byte* srl, const NdsGame& game) {
    std::copy(game.header.begin(), game.header.end(), srl);
    for (unsigned i = 0; i < 4; ++i) {
        const Byte ch = Byte(game.id >> (i * 8));
        srl[0x0F - i] = ch;
        srl[DsiTitleId + i] = ch;
    }
    // "sd:/" is already present in the executable. Leave room for NUL.
    auto* path = srl + PathOffset;
    std::fill_n(path, NdsPathBytes, 0);
    std::copy(game.path.begin() + 1, game.path.end(), path);
    writeBanner(srl + BannerOffset, game);
    put16(srl + HeaderCrc, crc16(srl, HeaderCrc));
}

bool validLayout(const Byte* data) {
    // CIA header fields are little-endian. Only the single bundled SRL
    // fits the offsets above. The content record stores its size big-endian.
    const auto field = [data](unsigned pos) {
        const auto* p = data + pos;
        return p[0] | (unsigned(p[1]) << 8) | (unsigned(p[2]) << 16) | (unsigned(p[3]) << 24);
    };
    if (field(0) != 0x2020 || field(4) != 0 || field(8) != 0xA00 ||
        field(12) != 0x350 || field(16) != 0xB34 || field(20) != 0 ||
        field(24) != SrlSize || field(28) != 0) return false;

    Byte size[8];
    putBigEndian(size, SrlSize);
    return data[ContentCount] == 0 && data[ContentCount + 1] == 1 &&
           field(ContentRecord + 4) == 0 &&
           !std::memcmp(data + ContentRecord + 8, size, sizeof(size));
}

bool validTemplate(LauncherImage image) {
    if (!image.data || image.size != PackageSize || !validLayout(image.data)) return false;
    const auto* srl = image.data + Content;
    const Byte title[] = {'#', '#', '#', '#', 4, 0, 3, 0};
    constexpr char marker[] = "sd:/<<<Start NDS Path";
    Byte digest[32];
    calc_sha_256(digest, srl, SrlSize);
    return !std::memcmp(digest, image.data + ContentDigest, sizeof(digest)) &&
           !std::memcmp(srl + DsiTitleId, title, sizeof(title)) &&
           !std::memcmp(srl + PathOffset - 4, marker, sizeof(marker) - 1) &&
           srl[BannerOffset] == 3 && srl[BannerOffset + 1] == 1;
}

} // namespace

bool matchesShortcut(Key target, const Package& package) {
    if (target.medium != Medium::Nand || kindOf(target) != Kind::Dsi ||
        package.size() != PackageSize || !validLayout(package.data())) return false;
    Byte expected[8];
    putBigEndian(expected, target.id);
    const auto* data = package.data();
    const auto* srl = data + Content;
    if (std::memcmp(data + TicketId, expected, 8) || std::memcmp(data + TmdId, expected, 8) ||
        std::memcmp(srl + 0x0C, expected + 4, 4)) return false;
    const Byte twlId[] = {expected[7], expected[6], expected[5], expected[4], 4, 0, 3, 0};
    return !std::memcmp(srl + DsiTitleId, twlId, 8);
}

bool buildShortcut(LauncherImage image, const NdsGame& game, Package& output) {
    output.clear();
    if (!validTemplate(image) || !validNdsPath(game.path) || game.id != shortcutId(game))
        return false;
    output.assign(image.data, image.data + image.size);
    auto* data = output.data();
    fillLauncher(data + Content, game);
    putBigEndian(data + TicketId, game.id);
    putBigEndian(data + TmdId, game.id);

    // Recalculate the content, content record and table checksums.
    auto* tmd = data + Tmd;
    calc_sha_256(data + ContentDigest, data + Content, SrlSize);
    calc_sha_256(tmd + 0x208, data + ContentRecord, 0x30);
    calc_sha_256(tmd + 0x1E4, tmd + 0x204, 0x900);
    return true;
}

} // namespace octet
