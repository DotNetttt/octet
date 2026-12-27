#include "library.hpp"
#include <algorithm>
#include <cstdio>

namespace octet {

Tab tabOf(Id id) {
    const auto high = std::uint32_t(id >> 32);
    return (high & 0xFFFF8000u) == 0x00048000u || (high >> 16) == 3 ? Tab::Twl : Tab::Ctr;
}

Kind kindOf(Key key) {
    // Classification and uninstall privileges are intentionally separate.
    const auto high = std::uint32_t(key.id >> 32);
    if (!std::uint32_t(key.id)) return Kind::Other;
    if (key.medium == Medium::SD) {
        switch (high) {
        case 0x00040000: return Kind::App;
        case 0x00040002: return Kind::Demo;
        case 0x0004000E: return Kind::Update;
        case 0x0004008C: return Kind::Dlc;
        }
    }
    if (key.medium == Medium::Nand && high == 0x00048004) return Kind::Dsi;
    if ((high >> 16) == 4 && (high & ((high & 0x8000u) ? 1u : 0x10u))) return Kind::System;
    return Kind::Other;
}

bool userKind(Kind kind) {
    return kind == Kind::App || kind == Kind::Demo || kind == Kind::Update ||
           kind == Kind::Dlc || kind == Kind::Dsi;
}

bool related(Id a, Id b) {
    // The variation byte can differ between a game and its additional content.
    return a == b || (tabOf(a) == Tab::Ctr && tabOf(b) == Tab::Ctr &&
                      (a & 0x0FFFFF00ULL) == (b & 0x0FFFFF00ULL));
}

bool removable(Key key, Id running) {
    return running && userKind(kindOf(key)) && !related(key.id, running);
}

bool systemRemovable(Key key, Id running) {
    // Only named system categories on internal storage can enter the dedicated
    // one-title flow. No fallback from a refused user-title request.
    if (!running || key.medium != Medium::Nand || !std::uint32_t(key.id) ||
        related(key.id, running) || kindOf(key) != Kind::System) return false;
    switch (key.id >> 32) {
    case 0x00040010: // CTR system application
    case 0x0004001B: // System data archives
    case 0x00040030: // Applet
    case 0x0004009B: // Shared data
    case 0x000400DB: // System data
    case 0x00040130: // Module
    case 0x00040138: // Firmware
    case 0x00048005: // TWL system application
    case 0x0004800F: // TWL system data
        return true;
    default: return false;
    }
}

bool validStamp(Key requested, const Stamp& stamp) {
    // Reject malformed AM responses before adding sizes or preparing a batch.
    return requested == stamp.key && stamp.bytes < (1ULL << 40);
}

bool sameStamp(const Stamp& a, const Stamp& b) {
    return a.key == b.key && a.bytes == b.bytes && a.version == b.version && a.type == b.type;
}

Language resolveLanguage(Language option, Language system) {
    const auto language = option == Language::System ? system : option;
    return language == Language::French ? Language::French : Language::English;
}

const char* Locale::kindName(Kind kind) const {
    switch (kind) {
    case Kind::App: return "Application";
    case Kind::Demo: return (*this)("Démo", "Demo");
    case Kind::Update: return (*this)("Mise à jour", "Update");
    case Kind::Dlc: return "DLC";
    case Kind::Dsi: return "DSiWare";
    case Kind::System: return (*this)("Système", "System");
    case Kind::Other: break;
    }
    return (*this)("Autre", "Other");
}

const char* Locale::mediumName(Medium medium) const {
    return medium == Medium::SD ? (*this)("Carte SD", "SD card") : "NAND";
}

const char* tabName(Tab tab) { return tab == Tab::Ctr ? "Nintendo 3DS" : "DSiWare"; }
const char* Locale::orderName(Order order) const {
    switch (order) {
    case Order::Name: return (*this)("Nom A–Z", "Name A–Z");
    case Order::Smallest: return (*this)("Taille ↑", "Size ↑");
    case Order::Biggest: return (*this)("Taille ↓", "Size ↓");
    }
    return "";
}

const char* Locale::languageName(Language option) const {
    if (option == Language::System) return (*this)("Système", "System");
    return option == Language::French ? "Français" : "English";
}

const char* Locale::paletteName(Palette palette) const {
    switch (palette) {
    case Palette::Melon: return "Melon";
    case Palette::Kiwi: return "Kiwi";
    case Palette::Mango: return (*this)("Mangue", "Mango");
    case Palette::Blueberry: return (*this)("Myrtille", "Blueberry");
    case Palette::Grape: return (*this)("Raisin", "Grape");
    case Palette::Pitaya: return "Pitaya";
    case Palette::Count: break;
    }
    return "";
}

const char* Locale::hostWarning() const {
    return (*this)("Hôte inconnu · utilisez Octet.cia pour supprimer",
                   "Unknown host · use Octet.cia to delete titles");
}

std::string idText(Id id) {
    char buf[17];
    std::snprintf(buf, sizeof(buf), "%08lX%08lX", (unsigned long)(id >> 32),
                  (unsigned long)std::uint32_t(id));
    return buf;
}

std::string hexCode(Error error) {
    char buf[11];
    std::snprintf(buf, sizeof(buf), "0x%08lX", (unsigned long)error);
    return buf;
}

std::string Locale::fallbackName(Key key) const {
    if (tabOf(key.id) == Tab::Twl) {
        std::string code;
        for (int shift = 24; shift >= 0; shift -= 8) {
            unsigned c = (key.id >> shift) & 255;
            if (c < 33 || c > 126) break;
            code += char(c);
        }
        if (code.size() == 4) return "TWL-" + code;
    }
    const char* type = kindName(kindOf(key));
    switch (key.id >> 32) {
    case 0x00040138: type = (*this)("Micrologiciel", "Firmware"); break;
    case 0x00040130: type = "Module"; break;
    case 0x00040030: type = "Applet"; break;
    case 0x0004001B:
    case 0x0004009B:
    case 0x000400DB:
    case 0x0004800F: type = (*this)("Données système", "System data"); break;
    }
    return std::string(type) + " " + idText(key.id).substr(8);
}

std::string Locale::sizeText(Bytes bytes) const {
    static const char* english[] = {"B", "KiB", "MiB", "GiB", "TiB", "PiB", "EiB"};
    static const char* french[] = {"o", "Kio", "Mio", "Gio", "Tio", "Pio", "Eio"};
    const auto units = en() ? english : french;
    unsigned unit = 0;
    Bytes step = 1;
    while (unit < 6 && bytes / step >= 1024) { ++unit; step *= 1024; }
    const auto whole = bytes / step;
    const unsigned factor = !unit || whole >= 100 ? 1 : (whole >= 10 ? 10 : 100);
    // Keep arithmetic integral for small ARM systems and avoid overflow near UINT64_MAX.
    auto tenths = whole * factor;
    if (step > 1) {
        const auto scale = std::max<Bytes>(1, step >> 32);
        tenths += (((bytes % step) / scale) * factor + (step / scale) / 2) / (step / scale);
    }
    if (tenths == 1024 * factor && unit < 6) return std::string("1 ") + units[unit + 1];
    std::string result = std::to_string((unsigned long)(tenths / factor));
    auto decimals = (unsigned)(tenths % factor);
    if (decimals) {
        result += en() ? '.' : ',';
        if (factor == 100 && decimals < 10) result += '0';
        if (factor == 100 && decimals % 10 == 0) decimals /= 10;
        result += std::to_string(decimals);
    }
    return result + " " + units[unit];
}

std::string Locale::blockText(Bytes bytes) const {
    const auto blocks = bytes / BlockSize + (bytes % BlockSize != 0);
    std::string s = std::to_string(blocks);
    for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(i, en() ? "," : " ");
    if (en()) return s + (blocks == 1 ? " block" : " blocks");
    return s + (blocks > 1 ? " blocs" : " bloc");
}

std::string Locale::titleCount(std::size_t n) const {
    if (en()) return std::to_string(n) + (n == 1 ? " title" : " titles");
    return std::to_string(n) + (n > 1 ? " titres" : " titre");
}

std::string sortKey(const std::string& name) {
    std::string result;
    for (std::size_t i = 0; i < name.size();) {
        const auto start = i;
        auto cp = nextCodepoint(name, i);
        if (cp >= 'A' && cp <= 'Z') cp += 32;
        if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) cp += 32;
        if (cp >= 0xE0 && cp <= 0xE5) cp = 'a';
        if (cp == 0xE7) cp = 'c';
        if (cp >= 0xE8 && cp <= 0xEB) cp = 'e';
        if (cp >= 0xEC && cp <= 0xEF) cp = 'i';
        if (cp == 0xF1) cp = 'n';
        if (cp >= 0xF2 && cp <= 0xF6) cp = 'o';
        if (cp >= 0xF9 && cp <= 0xFC) cp = 'u';
        if (cp < 128) result += char(cp);
        else result.append(name, start, i - start);
    }
    return result;
}

std::string encodeOptions(const Options& options) {
    return std::string("OCT2\n") + (options.showSystem ? "1" : "0") +
           (options.layout == Layout::List ? "1" : "0") + char('0' + int(options.order)) +
           char('0' + int(options.language)) + char('0' + int(options.palette)) + "\n";
}

Options decodeOptions(const std::string& data) {
    // Migrate the original display preferences without persisting any authorization.
    const bool legacy = data.size() == 9 && data.compare(0, 5, "OCT1\n") == 0;
    if (!legacy && (data.size() != 11 || data.compare(0, 5, "OCT2\n"))) return {};
    if (data.back() != '\n' || data[5] < '0' || data[5] > '1' ||
        data[6] < '0' || data[6] > '1' || data[7] < '0' || data[7] > '2') return {};
    Options result{data[5] == '1', Layout(data[6] - '0'), Order(data[7] - '0')};
    if (!legacy) {
        if (data[8] < '0' || data[8] > '2' ||
            data[9] < '0' || data[9] >= '0' + int(Palette::Count)) return {};
        result.language = Language(data[8] - '0');
        result.palette = Palette(data[9] - '0');
    }
    return result;
}

} // namespace octet
