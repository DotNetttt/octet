#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace octet {

using Id = std::uint64_t;
using Bytes = std::uint64_t;
using Error = std::uint32_t;
constexpr std::size_t MaxTitles = 2048; // Per medium. Never truncate an inventory.
constexpr int IconSide = 48;
constexpr int BlockSize = 128 * 1024;
constexpr Error InvalidInventory = 0x0C7E0001;
constexpr Error DifferentTitle = 0x0C7E0002;
constexpr Error ProtectedTitle = 0x0C7E0003;
constexpr Error MissingIdentity = 0x0C7E0004;
constexpr Error InvalidInfo = 0x0C7E0005;
constexpr Error NoSD = 0x0C7E0006;

enum class Medium { SD, Nand };
enum class Tab { Ctr, Twl };
enum class Kind { App, Demo, Update, Dlc, Dsi, System, Other };
enum class Order { Biggest, Name, Smallest };
enum class Layout { Grid, List };
enum class Language { System, French, English };
enum class Palette { Melon, Kiwi, Mango, Blueberry, Grape, Pitaya, Count };
constexpr unsigned ScanBlock = 32;

struct Key {
    Id id = 0;
    Medium medium = Medium::SD;
};
inline bool operator==(Key a, Key b) { return a.id == b.id && a.medium == b.medium; }

struct Stamp {
    Key key;
    Bytes bytes = 0;
    std::uint32_t type = 0;
    std::uint16_t version = 0;
};

struct Space {
    Bytes capacity = 0;
    Bytes available = 0;
    bool valid() const { return capacity && available <= capacity; }
};

// The UI uses ordinary top-down RGB565, independently of the source icon format.
struct Icon {
    std::array<std::uint16_t, IconSide * IconSide> pixels{};
};

// Store the packed DSi animation instead of expanding up to 64 separate icons.
struct Animation {
    std::array<std::uint8_t, 4096> tiles{};
    std::array<std::uint16_t, 128> palettes{};
    std::array<std::uint16_t, 64> steps{};
    unsigned duration = 0;
    int lastFrame = -1;
    bool render(Icon& icon, std::uint64_t timeMs);
};

struct Title {
    Stamp stamp;
    std::string name;
    std::shared_ptr<Icon> icon;
    Error error = 0;
    bool selected = false;
    std::string french, english;
    std::shared_ptr<Animation> animation;
    bool inheritedIcon = false;
    bool detailsReady = false;
};

struct Options {
    bool showSystem = false;
    Layout layout = Layout::Grid;
    Order order = Order::Biggest;
    Language language = Language::System;
    Palette palette = Palette::Melon;
};

struct Totals {
    std::size_t count = 0;
    Bytes bytes = 0;
};

class SdForwarders;

struct Service {
    virtual ~Service() = default;
    virtual SdForwarders* forwarders() { return nullptr; }
    virtual Id runningProgram() = 0;
    virtual Language systemLanguage() = 0;
    virtual Space space(Tab tab) = 0;
    virtual Error list(Medium medium, std::vector<Id>& ids) = 0;
    virtual Error lookup(Key key, Stamp& stamp) = 0;
    virtual Error lookupMany(Medium medium, const Id* ids, unsigned count, Stamp* out) = 0;
    virtual void metadata(Title& title) = 0;
    virtual Error removeUserTitle(Key key) = 0;
    virtual Error removeSystemTitle(Key key) = 0;
    virtual bool save(const Options& options) = 0;
};

Tab tabOf(Id id);
Kind kindOf(Key key);
bool userKind(Kind kind);
bool related(Id a, Id b);
bool removable(Key key, Id running);
bool systemRemovable(Key key, Id running);
bool validStamp(Key requested, const Stamp& stamp);
bool sameStamp(const Stamp& a, const Stamp& b);
const char* tabName(Tab tab);
std::string idText(Id id);
std::string hexCode(Error error);
Language resolveLanguage(Language option, Language system);
struct Locale {
    Language language = Language::French;
    bool en() const { return language == Language::English; }
    const char* operator()(const char* fr, const char* eng) const { return en() ? eng : fr; }
    const char* kindName(Kind kind) const;
    const char* mediumName(Medium medium) const;
    const char* orderName(Order order) const;
    const char* languageName(Language option) const;
    const char* paletteName(Palette palette) const;
    const char* hostWarning() const;
    std::string fallbackName(Key key) const;
    std::string sizeText(Bytes bytes) const;
    std::string blockText(Bytes bytes) const;
    std::string titleCount(std::size_t n) const;
};
std::string sortKey(const std::string& name);
std::string encodeOptions(const Options& options);
Options decodeOptions(const std::string& data);

bool decodeSmdh(Title& title, const std::uint8_t* data, std::size_t length);
bool decodeBanner(Title& title, const std::uint8_t* data, std::size_t length);
std::string utf16Name(const std::uint8_t* data, std::size_t units, bool banner);
std::uint32_t nextCodepoint(const std::string& text, std::size_t& offset);

} // namespace octet
