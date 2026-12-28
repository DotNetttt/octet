#include "app.hpp"
#include <algorithm>

namespace octet {

App::App(Service& backend, Options initial)
    : options(initial), lang{resolveLanguage(options.language, backend.systemLanguage())},
      service(backend) {}

void App::startScan() {
    mode = Mode::Scan;
    dirty = true;
    unreadable = 0;
    message.clear();
    blockStart = blockEnd = 0;
    foreground.clear();
    foregroundPos = backgroundPos = 0;
    previousTitles.clear();
    if (reporting || revealing) previousTitles.swap(titles);
    titles.clear();
    queue.clear();
    for (auto& items : view) items.clear();
    if (!reporting) {
        batch.clear();
        systemTarget = {};
    }
    running = service.runningProgram();

    for (auto medium : {Medium::SD, Medium::Nand}) {
        std::vector<Id> ids;
        auto& err = listErrors[int(medium)];
        err = service.list(medium, ids);
        if (err) continue;
        std::sort(ids.begin(), ids.end());
        if (ids.size() > MaxTitles || (!ids.empty() && !ids.front()) ||
            std::adjacent_find(ids.begin(), ids.end()) != ids.end()) {
            err = InvalidInventory;
            continue;
        }
        // Always enumerate and validate the full medium. Avoid opening icons
        // or querying details of the many hidden system components.
        for (auto id : ids) {
            Key key{id, medium};
            if (options.showSystem || userKind(kindOf(key))) queue.push_back(key);
        }
    }
    titles.reserve(queue.size());
    storage[0] = service.space(Tab::Ctr);
    storage[1] = service.space(Tab::Twl);
    if (queue.empty()) finishScan();
}

void App::scanOne() {
    if (mode != Mode::Scan) return;
    if (readingIcons()) {
        ensureDetails(foreground[foregroundPos++]);
        if (foregroundPos == foreground.size()) {
            foreground.clear();
            mode = afterDetails;
            if (options.order == Order::Name) rebuild();
            dirty = true;
        }
        return;
    }
    if (titles.size() >= queue.size()) return;
    const auto pos = titles.size();
    const auto key = queue[pos];
    if (pos == blockEnd) {
        blockStart = pos;
        Id ids[ScanBlock];
        unsigned count = 0;
        while (count < ScanBlock && pos + count < queue.size() &&
               queue[pos + count].medium == key.medium) {
            ids[count] = queue[pos + count].id;
            ++count;
        }
        blockEnd = pos + count;
        if (service.lookupMany(key.medium, ids, count, block.data())) block.fill({});
    }

    Title t;
    t.stamp = block[pos - blockStart];
    // An IPC failure or a mismatched entry degrades only the affected rows.
    if (!validStamp(key, t.stamp)) {
        t.stamp = {};
        t.error = service.lookup(key, t.stamp);
        if (!t.error && !validStamp(key, t.stamp)) t.error = InvalidInfo;
    }
    if (t.error) {
        ++unreadable;
        t.stamp = {key};
        t.detailsReady = true;
    } else {
        const auto old = std::lower_bound(previousTitles.begin(), previousTitles.end(), key,
            [](const Title& item, Key k) {
                const auto a = item.stamp.key;
                return a.medium == k.medium ? a.id < k.id : a.medium < k.medium;
            });
        if (old != previousTitles.end() && !old->error && sameStamp(t.stamp, old->stamp)) {
            t = std::move(*old);
            t.selected = revealing && t.selected;
        }
    }
    titles.push_back(std::move(t));
    if (titles.size() == queue.size()) finishScan();
}

Title* App::findBase(Key key) {
    const auto kind = kindOf(key);
    if (kind != Kind::Update && kind != Kind::Dlc) return nullptr;
    auto find = [&](Id id) -> Title* {
        // Titles stay in (medium, id) order even when either view is sorted.
        auto it = std::lower_bound(titles.begin(), titles.end(), id, [](const Title& t, Id v) {
            return t.stamp.key.medium == Medium::SD && t.stamp.key.id < v;
        });
        if (it == titles.end() || it->stamp.key.medium != Medium::SD ||
            it->stamp.key.id != id || it->error) return nullptr;
        return &*it;
    };
    const auto base = 0x0004000000000000ULL | std::uint32_t(key.id);
    auto* match = find(base);
    if (match || kind == Kind::Update) return match;
    return find(base & ~Id(255));
}

void App::label(Title& t) {
    if (!t.detailsReady) {
        t.name = lang("Chargement…", "Loading…");
        return;
    }
    if (t.inheritedIcon) {
        t.icon.reset();
        t.inheritedIcon = false;
    }
    t.name = lang.en() && !t.english.empty() ? t.english : t.french;
    if (!t.error) {
        if (auto* base = findBase(t.stamp.key); base && base->detailsReady) {
            if (!t.icon && base->icon) {
                t.icon = base->icon;
                t.inheritedIcon = true;
            }
            if (t.name.empty()) t.name = base->name;
        }
    }
    if (t.name.empty()) t.name = lang.fallbackName(t.stamp.key);
}

void App::ensureDetails(std::size_t index) {
    Title& t = titles[index];
    if (t.detailsReady) return;
    if (auto* base = findBase(t.stamp.key); base && !base->detailsReady)
        ensureDetails(std::size_t(base - titles.data()));
    t.name.clear();
    service.metadata(t);
    t.french = std::move(t.name);
    t.detailsReady = true;
    label(t);
}

void App::localize() {
    // All SD base titles precede their updates/DLC in the inventory.
    for (auto& t : titles) label(t);
    rebuild();
}

void App::prepareDetails(bool wholePage) {
    foreground.clear();
    foregroundPos = 0;
    if (options.order == Order::Name) {
        // A stable name sort only needs this tab. The other tab can finish
        // in the background, then gets sorted when it is opened.
        for (auto i : visible())
            if (!titles[i].detailsReady) foreground.push_back(i);
        if (foreground.empty()) rebuild();
    } else if (wholePage) {
        const auto first = page() * pageSize();
        const auto end = std::min(first + pageSize(), unsigned(visible().size()));
        for (auto i = first; i < end; ++i)
            if (!titles[visible()[i]].detailsReady) foreground.push_back(visible()[i]);
    } else if (current() && !current()->detailsReady) {
        // Sizes come from AM. Only the focused item needs an icon before
        // the first interactive frame, even when the grid has 18 slots.
        foreground.push_back(visible()[position()]);
    }
    if (foreground.empty()) return;
    afterDetails = mode;
    mode = Mode::Scan;
    dirty = true;
}

bool App::preloadOne() {
    if (mode != Mode::Browse && mode != Mode::Settings) return false;
    // New pages and the current item always take precedence over idle work.
    const auto first = page() * pageSize();
    const auto end = std::min(first + pageSize(), unsigned(visible().size()));
    if (current() && !current()->detailsReady) {
        ensureDetails(visible()[position()]);
        dirty = true;
        return true;
    }
    for (auto i = first; i < end; ++i) {
        if (titles[visible()[i]].detailsReady) continue;
        ensureDetails(visible()[i]);
        dirty = true;
        return true;
    }
    while (backgroundPos < titles.size() && titles[backgroundPos].detailsReady) ++backgroundPos;
    if (backgroundPos == titles.size()) return false;
    ensureDetails(backgroundPos++);
    return true;
}

void App::finishScan() {
    previousTitles.clear();
    localize();
    if (reporting) {
        verifyResults();
        reporting = false;
        mode = Mode::Report;
        reviewPage = 0;
    } else {
        mode = revealing ? Mode::Settings : Mode::Browse;
        revealing = false;
        prepareDetails();
        if (!running) notify(lang.hostWarning());
        else if (std::any_of(visible().begin(), visible().end(),
                             [&](std::size_t i) { return titles[i].error != 0; }))
            notify(lang("Certains titres sont illisibles et verrouillés", "Unreadable titles are locked"));
    }
    dirty = true;
}

void App::rebuild() {
    std::size_t previous[2] = {titles.size(), titles.size()};
    for (int i = 0; i < 2; ++i) {
        if (cursor[i] < view[i].size()) previous[i] = view[i][cursor[i]];
        view[i].clear();
    }
    std::vector<std::string> keys;
    if (options.order == Order::Name) keys.resize(titles.size());
    for (std::size_t i = 0; i < titles.size(); ++i) {
        const auto key = titles[i].stamp.key;
        if (!userKind(kindOf(key)) && !options.showSystem) continue;
        if (options.order == Order::Name) keys[i] = sortKey(titles[i].name);
        view[int(tabOf(key.id))].push_back(i);
    }

    for (int i = 0; i < 2; ++i) {
        auto& items = view[i];
        std::sort(items.begin(), items.end(), [&](std::size_t x, std::size_t y) {
            const Title& a = titles[x];
            const Title& b = titles[y];
            if (bool(a.error) != bool(b.error)) return !a.error;
            if (options.order != Order::Name && a.stamp.bytes != b.stamp.bytes)
                return options.order == Order::Biggest ? a.stamp.bytes > b.stamp.bytes :
                                                        a.stamp.bytes < b.stamp.bytes;
            if (!keys.empty() && keys[x] != keys[y]) return keys[x] < keys[y];
            if (a.stamp.key.id != b.stamp.key.id) return a.stamp.key.id < b.stamp.key.id;
            return a.stamp.key.medium < b.stamp.key.medium;
        });
        auto it = std::find(items.begin(), items.end(), previous[i]);
        if (it != items.end()) cursor[i] = unsigned(it - items.begin());
        else if (cursor[i] >= items.size()) cursor[i] = items.empty() ? 0u : unsigned(items.size() - 1);
    }
}

const Title* App::current() const {
    return visible().empty() ? nullptr : &titles[visible()[position()]];
}

Totals App::picked() const {
    Totals totals;
    for (auto i : visible()) {
        const Title& t = titles[i];
        if (!t.selected || !canPick(t)) continue;
        ++totals.count;
        totals.bytes += t.stamp.bytes;
    }
    return totals;
}

Totals App::total() const {
    Totals totals;
    for (auto i : visible()) {
        ++totals.count;
        totals.bytes += titles[i].stamp.bytes;
    }
    return totals;
}

const char* App::lockReason(const Title& t) const {
    auto kind = kindOf(t.stamp.key);
    if (t.error) return lang("Infos indisponibles", "Details unavailable");
    if (!running) return lang("Lecture seule", "Read only");
    if (related(t.stamp.key.id, running)) return lang("Programme actif", "Running title");
    if (kind == Kind::System) return lang("Programme système", "System title");
    if (!userKind(kind)) return lang("Titre protégé", "Protected title");
    return nullptr;
}

bool App::canPick(const Title& t) const {
    return !t.error && removable(t.stamp.key, running);
}

bool App::canInspectSystem(const Title& t) const {
    return options.showSystem && !t.error && systemRemovable(t.stamp.key, running);
}

void App::animate() {
    if (tab != Tab::Twl || (mode != Mode::Browse && mode != Mode::Settings)) return;
    const unsigned start = page() * pageSize();
    const auto end = std::min(start + pageSize(), unsigned(visible().size()));
    for (unsigned i = start; i < end; ++i) {
        auto& t = titles[visible()[i]];
        if (t.animation && t.icon && t.animation->render(*t.icon, clockMs)) dirty = true;
    }
}

} // namespace octet
