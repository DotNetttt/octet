#pragma once

#include "forwarder.hpp"

namespace octet {

constexpr unsigned GridColumns = 6;
constexpr unsigned GridPage = GridColumns * 3;
constexpr unsigned ListPage = 6;
constexpr unsigned ReviewPage = 4;
constexpr unsigned HoldMs = 2000;
constexpr unsigned SystemHoldMs = 5000;
constexpr unsigned SettingsCount = 8;
constexpr int SettingsTop = 30, SettingsRow = 23;

enum class Mode { Scan, Browse, Settings, Forwarder, Review, Removing, Report };
enum class Outcome { Waiting, Interrupted, Refused, Failed, Requested, Removed, StillThere, Unverified };

struct Entry {
    Stamp stamp;
    std::string name;
    Outcome outcome = Outcome::Waiting;
    Error error = 0;
};

enum Button : unsigned {
    A = 1, B = 2, Select = 4, Start = 8, Right = 16, Left = 32, Up = 64, Down = 128,
    R = 256, L = 512, X = 1024, Y = 2048, PrevPage = 4096, NextPage = 8192
};

struct Input {
    unsigned down = 0;
    unsigned held = 0;
    unsigned repeat = 0;
    int x = -1, y = -1; // Only set on the first frame of a touch.
    int swipe = 0; // -1 or +1 for a horizontal swipe on the title details.
    bool touching = false;
    bool tap(int left, int top, int width, int height) const {
        return x >= left && x < left + width && y >= top && y < top + height;
    }
};

class App {
public:
    explicit App(Service& service, Options options = {});
    void startScan();
    void scanOne();
    bool preloadOne();
    void input(const Input& input, std::uint64_t now);
    void suspend();
    void removeNext();
    void createForwarder();
    void afterFrame() { dirty = false; }

    const Title* current() const;
    const std::vector<std::size_t>& visible() const { return view[int(tab)]; }
    unsigned position() const { return cursor[int(tab)]; }
    unsigned pageSize() const { return options.layout == Layout::Grid ? GridPage : ListPage; }
    unsigned page() const { return position() / pageSize(); }
    unsigned pages() const { return (visible().size() + pageSize() - 1) / pageSize(); }
    unsigned reviewPages() const { return (batch.size() + ReviewPage - 1) / ReviewPage; }
    Totals picked() const;
    Totals total() const;
    Totals confirmed() const;
    bool canPick(const Title& title) const;
    bool canInspectSystem(const Title& title) const;
    bool systemReview() const { return systemTarget.key.id != 0; }
    unsigned holdDuration() const { return systemReview() ? SystemHoldMs : HoldMs; }
    bool readOnly() const { return !running; }
    bool readingIcons() const { return !foreground.empty(); }
    unsigned scanCount() const { return readingIcons() ? foreground.size() : queue.size(); }
    unsigned scanProgress() const { return readingIcons() ? foregroundPos : titles.size(); }
    Error inventoryError(Medium medium) const { return listErrors[int(medium)]; }
    const char* lockReason(const Title& title) const;

    Mode mode = Mode::Scan;
    Tab tab = Tab::Ctr;
    Options options;
    Locale lang;
    Space storage[2]{};
    std::vector<Title> titles;
    std::vector<Entry> batch;
    std::string message;
    ForwardPanel forward;
    unsigned setting = 0, reviewPage = 0, holdMs = 0, processed = 0;
    unsigned unreadable = 0;
    bool armed = false;
    bool quit = false;
    bool dirty = true;

private:
    Service& service;
    Id running = 0;
    Error listErrors[2]{};
    std::vector<Key> queue;
    std::vector<Title> previousTitles;
    std::vector<std::size_t> foreground;
    std::size_t foregroundPos = 0, backgroundPos = 0;
    Mode afterDetails = Mode::Browse;
    std::array<Stamp, ScanBlock> block{};
    std::size_t blockStart = 0, blockEnd = 0;
    bool revealing = false;
    Stamp systemTarget{};
    std::vector<std::size_t> view[2];
    unsigned cursor[2]{};
    bool reporting = false, holding = false;
    std::uint64_t holdStart = 0, lastHold = 0, messageEnd = 0;
    std::uint64_t clockMs = 0;

    void finishScan();
    void localize();
    void label(Title& t);
    void ensureDetails(std::size_t index);
    void prepareDetails(bool wholePage = false);
    Title* findBase(Key key);
    void animate();
    void beginSystemReview(const Title& title);
    void rebuild();
    void advanceCursor(int delta);
    void jumpPage(int delta);
    void browse(const Input& input);
    void settings(const Input& input);
    void openForwarder();
    void closeForwarder();
    void openFolder(const std::string& path, const std::string& focus = {});
    void browseFiles(const Input& input);
    void review(const Input& input);
    void moveReview(const Input& input);
    void changeOrder(int step = 1);
    void storeOptions();
    void notify(const std::string& text);
    void beginReview();
    void resetHold();
    void endRemoval();
    void verifyResults();
};

} // namespace octet
