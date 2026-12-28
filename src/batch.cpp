#include "app.hpp"
#include <algorithm>

namespace octet {

void App::resetHold() {
    armed = holding = false;
    holdMs = 0;
    holdStart = lastHold = 0;
}

void App::beginSystemReview(const Title& t) {
    if (!canInspectSystem(t)) return;
    // This immutable snapshot is never created by page selection or by X.
    systemTarget = t.stamp;
    batch.clear();
    batch.push_back({t.stamp, t.name});
    reviewPage = processed = 0;
    message.clear();
    mode = Mode::Review;
    resetHold();
}

void App::beginReview() {
    systemTarget = {};
    batch.clear();
    for (auto i : visible()) {
        const auto& t = titles[i];
        if (!t.selected || !canPick(t) || tabOf(t.stamp.key.id) != tab) continue;
        ensureDetails(i);
        batch.push_back({t.stamp, t.name});
    }
    if (batch.empty()) {
        notify(lang("Cochez un ou plusieurs titres avec A", "Select one or more titles with A"));
        return;
    }
    reviewPage = processed = 0;
    message.clear();
    mode = Mode::Review;
    resetHold();
}

void App::moveReview(const Input& in) {
    const auto nav = in.down | in.repeat;
    const auto count = reviewPages();
    if (count < 2) return;
    if ((nav & (L | Left | Up | PrevPage)) || in.swipe < 0)
        reviewPage = (reviewPage + count - 1) % count;
    else if ((nav & (R | Right | Down | NextPage)) || in.swipe > 0)
        reviewPage = (reviewPage + 1) % count;
}

void App::review(const Input& in) {
    if ((in.down & B) || in.tap(12, 180, 296, 45)) {
        resetHold();
        systemTarget = {};
        mode = Mode::Browse;
        return;
    }
    const auto previousPage = reviewPage;
    moveReview(in);
    if (previousPage != reviewPage) resetHold();

    // Disarm on a new dialog, a navigation event, a gap in input sampling or
    // an interruption. No ordinary A+X hold is accepted for system titles.
    const unsigned chord = systemReview() ? (L | R | X) : (A | X);
    if (!in.held && in.x < 0 && !in.touching) {
        if (!armed || holding) dirty = true;
        resetHold();
        armed = true;
        return;
    }
    if (!armed) return;
    if (in.held != chord || in.x >= 0 || in.touching) {
        if (holding) { resetHold(); dirty = true; }
        return;
    }
    if (!holding) {
        holding = true;
        holdStart = clockMs;
    } else if (clockMs < lastHold || clockMs - lastHold > 250) {
        resetHold();
        dirty = true;
        return;
    }
    lastHold = clockMs;
    holdMs = unsigned(clockMs - holdStart);
    dirty = true;
    if (holdMs >= holdDuration()) {
        resetHold();
        mode = Mode::Removing;
        reviewPage = 0;
    }
}

void App::removeNext() {
    if (mode != Mode::Removing || processed >= batch.size()) return;
    auto& entry = batch[processed];
    const auto key = entry.stamp.key;
    // Re-check the current program, medium/category and exact installed title
    // before EACH call. A stale selection must never turn into a different job.
    const Id active = service.runningProgram();
    Stamp live{};
    if (!running || !active) entry.error = MissingIdentity;
    else if (active != running || tabOf(key.id) != tab) entry.error = ProtectedTitle;
    else if (systemReview() ?
             (!options.showSystem || batch.size() != 1 || !sameStamp(systemTarget, entry.stamp) ||
              !systemRemovable(key, active)) : !removable(key, active))
        entry.error = ProtectedTitle;
    else {
        entry.error = service.lookup(key, live);
        if (!entry.error && (!validStamp(key, live) || !sameStamp(live, entry.stamp)))
            entry.error = DifferentTitle;
    }
    if (entry.error) entry.outcome = Outcome::Refused;
    else {
        entry.error = systemReview() ? service.removeSystemTitle(key) : service.removeUserTitle(key);
        entry.outcome = entry.error ? Outcome::Failed : Outcome::Requested;
    }
    ++processed;
    dirty = true;
    if (entry.error || processed == batch.size()) endRemoval();
    else reviewPage = processed / ReviewPage;
}

void App::endRemoval() {
    for (auto& e : batch)
        if (e.outcome == Outcome::Waiting) e.outcome = Outcome::Interrupted;
    reporting = true;
    startScan();
}

void App::verifyResults() {
    // A successful IPC request alone is insufficient to report a removal.
    // The title must be absent from a complete new enumeration of its medium.
    for (auto& e : batch) {
        if (e.outcome != Outcome::Requested) continue;
        const auto err = inventoryError(e.stamp.key.medium);
        e.error = err;
        e.outcome = err ? Outcome::Unverified : Outcome::Removed;
        const auto key = e.stamp.key;
        const auto it = std::lower_bound(queue.begin(), queue.end(), key, [](Key a, Key b) {
            return a.medium == b.medium ? a.id < b.id : a.medium < b.medium;
        });
        if (it != queue.end() && *it == key) e.outcome = Outcome::StillThere;
    }
}

Totals App::confirmed() const {
    Totals result;
    for (const auto& entry : batch) {
        if (entry.outcome != Outcome::Removed) continue;
        ++result.count;
        result.bytes += entry.stamp.bytes;
    }
    return result;
}

} // namespace octet
