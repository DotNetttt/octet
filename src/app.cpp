#include "app.hpp"
#include <algorithm>

namespace octet {

void App::notify(const std::string& text) {
    message = text;
    messageEnd = clockMs + 2600;
    dirty = true;
}

void App::input(const Input& in, std::uint64_t now) {
    clockMs = now;
    if (!message.empty() && now >= messageEnd) { message.clear(); dirty = true; }
    if (in.down || in.repeat || in.x >= 0) dirty = true;
    if (in.down & Start) {
        if (mode == Mode::Removing) endRemoval();
        else if (mode == Mode::Review) { resetHold(); systemTarget = {}; mode = Mode::Browse; }
        else if (!reporting) quit = true;
        return;
    }
    switch (mode) {
    case Mode::Scan: break;
    case Mode::Browse: browse(in); break;
    case Mode::Settings: settings(in); break;
    case Mode::Forwarder: browseFiles(in); break;
    case Mode::Review: review(in); break;
    case Mode::Removing:
        if (((in.down | in.held) & B) || in.tap(10, 178, 300, 50)) endRemoval();
        break;
    case Mode::Report:
        if ((in.down & (A | B)) || in.tap(12, 180, 296, 45)) {
            batch.clear();
            systemTarget = {};
            mode = Mode::Browse;
        } else moveReview(in);
        break;
    }
    animate();
}

void App::advanceCursor(int delta) {
    message.clear();
    auto& pos = cursor[int(tab)];
    int count = int(visible().size());
    if (!count) return;
    int target = int(pos) + delta;
    if (target >= count && delta > 1 && (pos / GridColumns + 1) * GridColumns < unsigned(count))
        target = count - 1;
    else if (target >= count) target = delta > 1 ? pos % GridColumns : 0;
    else if (target < 0) {
        target = count - 1;
        if (delta < -1) {
            target = (target / GridColumns) * GridColumns + (pos % GridColumns);
            if (target >= count) target -= GridColumns;
            if (target < 0) target = int(pos);
        }
    }
    pos = unsigned(target);
}

void App::jumpPage(int delta) {
    message.clear();
    if (pages() < 2) return;
    const unsigned target = (int(page()) + int(pages()) + delta) % int(pages());
    cursor[int(tab)] = std::min(unsigned(visible().size() - 1), target * pageSize() + position() % pageSize());
}

void App::storeOptions() {
    if (!service.save(options)) notify(lang("Réglages temporaires · écriture SD impossible",
                                             "Could not save settings to the SD card"));
}

void App::changeOrder(int step) {
    options.order = Order((int(options.order) + step + 3) % 3);
    rebuild();
    storeOptions();
    if (options.order == Order::Name) prepareDetails();
}

void App::browse(const Input& in) {
    const auto nav = in.down | in.repeat;
    if ((in.down & Select) || in.tap(268, 0, 52, 39)) {
        setting = 0;
        mode = Mode::Settings;
        message.clear();
    } else if ((in.down & L) || in.tap(0, 0, 151, 39)) {
        tab = Tab::Ctr;
        if (options.order == Order::Name) prepareDetails();
        message.clear();
    } else if ((in.down & R) || in.tap(151, 0, 117, 39)) {
        tab = Tab::Twl;
        if (options.order == Order::Name) prepareDetails();
        message.clear();
    } else if (in.down & B) {
        for (auto i : visible()) titles[i].selected = false;
        message.clear();
    } else if ((in.down & X) || in.tap(156, 184, 155, 35)) {
        beginReview();
    } else if ((in.down & Y) || in.tap(9, 184, 141, 35)) {
        changeOrder();
    } else if ((in.down & A) || in.tap(9, 144, 302, 36)) {
        if (!current()) {
            startScan();
            return;
        }
        ensureDetails(visible()[position()]);
        auto& t = titles[visible()[position()]];
        if (canInspectSystem(t)) {
            beginSystemReview(t);
        } else if (const char* reason = lockReason(t)) {
            if (t.error) notify(hexCode(t.error) + lang(" · titre verrouillé", " · title locked"));
            else if (readOnly()) notify(lang.hostWarning());
            else notify(reason);
        } else {
            t.selected = !t.selected;
            message.clear();
        }
    } else if (in.swipe) advanceCursor(in.swipe);
    else if (in.down & PrevPage) jumpPage(-1);
    else if (in.down & NextPage) jumpPage(1);
    else if (nav & Up) advanceCursor(options.layout == Layout::Grid ? -int(GridColumns) : -1);
    else if (nav & Down) advanceCursor(options.layout == Layout::Grid ? int(GridColumns) : 1);
    else if (nav & Left) {
        if (options.layout == Layout::List) jumpPage(-1);
        else advanceCursor(-1);
    } else if (nav & Right) {
        if (options.layout == Layout::List) jumpPage(1);
        else advanceCursor(1);
    } else if (in.tap(109, 221, 102, 19)) quit = true;
}

void App::settings(const Input& in) {
    if (in.down & (B | Select) || in.tap(0, 214, 320, 26) || in.tap(257, 0, 63, 30)) {
        mode = Mode::Browse;
        return;
    }
    const auto nav = in.down | in.repeat;
    if (nav & Up) setting = (setting + SettingsCount - 1) % SettingsCount;
    else if (nav & Down) setting = (setting + 1) % SettingsCount;
    else {
        const int step = (in.down & Left) ? -1 : 1;
        if (in.tap(8, SettingsTop, 304, SettingsCount * SettingsRow))
            setting = (in.y - SettingsTop) / SettingsRow;
        else if (!(in.down & A) && !(setting < 5 && (in.down & (Left | Right)))) return;
        message.clear();
        switch (setting) {
        case 0:
            options.showSystem = !options.showSystem;
            storeOptions();
            if (options.showSystem) {
                revealing = true;
                startScan();
            } else rebuild();
            break;
        case 1:
            options.layout = options.layout == Layout::Grid ? Layout::List : Layout::Grid;
            storeOptions();
            break;
        case 2: changeOrder(step); break;
        case 3:
            options.language = Language((int(options.language) + step + 3) % 3);
            lang.language = resolveLanguage(options.language, service.systemLanguage());
            localize();
            storeOptions();
            break;
        case 4: {
            constexpr int count = int(Palette::Count);
            options.palette = Palette((int(options.palette) + count + step) % count);
            storeOptions();
            break;
        }
        case 5: {
            unsigned start = page() * pageSize();
            unsigned end = std::min(start + pageSize(), unsigned(visible().size()));
            bool found = false;
            for (unsigned i = start; i < end; ++i) {
                Title& t = titles[visible()[i]];
                if (canPick(t)) { t.selected = true; found = true; }
            }
            mode = Mode::Browse;
            if (!found) notify(lang("Aucun titre à cocher sur cette page", "No selectable titles on this page"));
            else prepareDetails(true);
            break;
        }
        case 6: startScan(); break;
        case 7: openForwarder(); break;
        }
    }
}

void App::suspend() {
    // A held confirmation must not survive HOME or a closed lid.
    resetHold();
    if (mode == Mode::Review) { mode = Mode::Browse; systemTarget = {}; }
    if (mode == Mode::Removing) endRemoval();
    if (mode == Mode::Forwarder && forward.step != ForwardStep::Result) {
        forward.step = ForwardStep::Files;
        forward.game = {};
        forward.error = 0;
    }
    dirty = true;
}

} // namespace octet
