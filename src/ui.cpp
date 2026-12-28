#include "ui.hpp"
#include <algorithm>

namespace octet::ui {

void caution(Canvas& c, int x, int y, int radius) {
    // A red triangle stays distinct from a lock, even on the pink palette.
    for (int border = 1; border >= 0; --border) {
        const int r = radius + border;
        for (int row = 0; row < r * 2 - 1; ++row) {
            const int half = (row + 1) / 2;
            c.rect(x - half, y - r + row, 2 * half + 1, 1, border ? 0x12141F : 0xED374A);
        }
    }
    const int d = radius >= 12 ? 2 : 1;
    c.round(x - d, y - radius / 2, 2 * d + 1, radius - d, d, Text);
    c.circle(x, y + radius / 2 + d, d, Text);
}

void check(Canvas& c, int x, int y, Color color) {
    c.line(x - 4, y, x - 1, y + 3, color);
    c.line(x - 1, y + 3, x + 5, y - 4, color);
}

void lock(Canvas& c, int x, int y, Color color) {
    c.round(x - 4, y - 6, 8, 10, 4, color);
    c.round(x - 2, y - 4, 4, 8, 2, Ink);
    c.round(x - 6, y - 1, 12, 8, 2, color);
    c.rect(x - 1, y + 1, 2, 3, Ink);
}

void glyphGear(Canvas& c, int x, int y, Color color, Color background) {
    for (int i = -1; i <= 1; ++i) {
        for (int j = -1; j <= 1; ++j) {
            if (!i && !j) continue;
            const int d = i && j ? 6 : 8;
            c.circle(x + i * d, y + j * d, 2, color);
        }
    }
    c.circle(x, y, 8, color);
    c.circle(x, y, 4, background);
}

void button(Canvas& c, int x, int y, int w, int h, Color fill, Color text,
            const std::string& key, const std::string& label) {
    c.round(x, y, w, h, 8, fill);
    const int mid = y + h / 2;
    if (key.empty()) {
        c.text(x + w / 2, mid - 1, label, Strong, text, Center, w - 12);
        return;
    }
    const auto face = widthOf(label, Strong) <= w - 38 ? Strong : Body;
    const auto s = fit(label, face, w - 38);
    const int start = x + (w - widthOf(s, face) - 25) / 2;
    c.circle(start + 9, mid, 9, text);
    c.text(start + 9, mid - 1, key, Small, fill, Center);
    c.text(start + 25, mid - 1, s, face, text);
}

void pageDisplay(Canvas& c, unsigned page, unsigned count, Color color) {
    if (!count) return;
    std::string label = std::to_string(page + 1) + " / " + std::to_string(count);
    if (count <= 7 && count > 1) {
        int x = 373 - widthOf(label, Small) - int(count) * 9;
        for (unsigned i = 0; i < count; ++i) {
            if (i == page) { c.round(x, 225, 11, 5, 2, color); x += 15; }
            else { c.circle(x + 2, 228, 2, Dim); x += 9; }
        }
    }
    c.text(386, 227, label, Small, Muted, EndAt);
}

namespace {

void header(Canvas& c, const App& app) {
    const auto& p = theme(app);
    c.rect(0, 0, c.w, 33, p.bar);
    c.rect(0, 32, c.w, 1, p.line);
    c.mark(22, 16, 23);
    c.text(40, 16, "Octet", Heading, Text);
    c.rect(99, 9, 1, 15, p.line);
    c.text(111, 16, app.lang.titleCount(app.visible().size()), Body, Muted);
    auto space = app.storage[int(app.tab)];
    auto label = std::string(app.tab == Tab::Ctr ? "SD  " : "TWL  ");
    label += space.valid() ? app.lang.sizeText(space.available) + app.lang(" libres", " free") :
                             app.lang("Espace inconnu", "Space unknown");
    c.text(387, 11, label, Small, Text, EndAt);
    c.round(274, 22, 113, 4, 2, p.line);
    if (space.valid()) {
        const auto used = space.capacity - space.available;
        const int occupied = int(113.0f * (float(used) / float(space.capacity)));
        c.round(274, 22, occupied, 4, 2, occupied >= 107 ? Gold : p.accent);
    }
}

void fallbackTile(Canvas& c, int x, int y, int side, const Title& t) {
    const auto kind = kindOf(t.stamp.key);
    const Color colors[] = {0x315CAA, 0x4561C6, 0x277BA7, 0x7854B5, 0x376AAF, 0x506178, 0x52667C};
    const auto color = colors[int(kind)];
    const int midX = x + side / 2, midY = y + side / 2;
    c.round(x, y, side, side, side / 6, color);
    if (kind == Kind::System || kind == Kind::Other) {
        glyphGear(c, midX, midY, 0xD5E4F6, color);
    } else if (kind == Kind::Dlc || kind == Kind::Update) {
        const int d = side > 24 ? 9 : 5;
        c.line(midX, midY - d, midX, midY + d, Text, 3);
        if (kind == Kind::Dlc) c.line(midX - d, midY, midX + d, midY, Text, 3);
        else {
            c.line(midX - d, midY, midX, midY - d, Text, 3);
            c.line(midX + d, midY, midX, midY - d, Text, 3);
        }
    } else {
        const int d = side / 4;
        const int gap = side / 16;
        for (int i : {-1, 1}) for (int j : {-1, 1}) {
            c.round(midX + (i < 0 ? -d - gap : gap), midY + (j < 0 ? -d - gap : gap),
                    d, d, d / 4, (i + j == 2) ? Mint : Text);
        }
    }
}

void tile(Canvas& c, int x, int y, int side, const Title& t) {
    if (t.icon) c.icon(x, y, side, *t.icon, side / 6);
    else fallbackTile(c, x, y, side, t);
}

void categoryBadge(Canvas& c, int x, int y, Kind kind) {
    if (kind != Kind::Update && kind != Kind::Dlc && kind != Kind::Demo) return;
    Color badge = kind == Kind::Update ? Blue : kind == Kind::Dlc ? Grape : Gold;
    c.round(x - 1, y - 1, 20, 17, 5, Ink);
    c.round(x, y, 18, 15, 4, badge);
    if (kind == Kind::Update) {
        c.line(x + 8, y + 3, x + 8, y + 11, Ink);
        c.line(x + 5, y + 6, x + 8, y + 3, Ink);
        c.line(x + 11, y + 6, x + 8, y + 3, Ink);
    } else if (kind == Kind::Dlc) {
        c.line(x + 5, y + 7, x + 12, y + 7, Ink);
        c.line(x + 8, y + 3, x + 8, y + 11, Ink);
    } else c.text(x + 9, y + 7, "D", Tiny, Ink, Center);
}

void grid(Canvas& c, const App& app) {
    const auto& p = theme(app);
    const auto start = app.page() * GridPage;
    for (unsigned n = 0; n < GridPage; ++n) {
        const auto index = start + n;
        const int x = 19 + 63 * (n % GridColumns), y = 41 + 59 * (n / GridColumns);
        if (index >= app.visible().size()) {
            c.round(x, y, 48, 48, 8, p.slot);
            c.circle(x + 24, y + 24, 2, p.line);
            continue;
        }
        const auto& t = app.titles[app.visible()[index]];
        if (index == app.position()) {
            c.round(x - 5, y - 5, 58, 58, 12, p.accent);
            c.round(x - 2, y - 2, 52, 52, 10, p.bg);
        } else if (t.selected) {
            c.round(x - 2, y - 2, 52, 52, 10, p.accent);
        }
        tile(c, x, y, 48, t);
        categoryBadge(c, x - 1, y + 34, kindOf(t.stamp.key));
        if (kindOf(t.stamp.key) == Kind::System) {
            caution(c, x + 43, y + 6, 10);
        } else if (t.selected || !app.canPick(t)) {
            c.circle(x + 44, y + 5, 10, p.bg);
            if (t.selected) {
                c.circle(x + 44, y + 5, 8, p.accent);
                check(c, x + 43, y + 4, Ink);
            } else lock(c, x + 44, y + 4, Gold);
        }
    }
}

void list(Canvas& c, const App& app) {
    const auto& p = theme(app);
    const auto start = app.page() * ListPage;
    for (unsigned n = 0; n < ListPage && n + start < app.visible().size(); ++n) {
        int y = 36 + n * 29;
        const auto& t = app.titles[app.visible()[start + n]];
        const bool current = start + n == app.position();
        const auto kind = kindOf(t.stamp.key);
        if (current) {
            c.round(8, y, 384, 28, 6, p.highlight);
            c.round(8, y + 3, 3, 22, 1, p.accent);
        } else if (n % 2 == 0) c.round(8, y, 384, 28, 6, p.slot);
        if (kind == Kind::System) caution(c, 25, y + 14);
        else if (!app.canPick(t)) lock(c, 25, y + 14, Gold);
        else if (t.selected) {
            c.round(18, y + 7, 14, 14, 4, p.accent);
            check(c, 24, y + 13, Ink);
        } else {
            c.round(18, y + 7, 14, 14, 4, Dim);
            c.round(20, y + 9, 10, 10, 2, current ? p.surface : p.bg);
        }
        tile(c, 41, y + 3, 22, t);
        const char* badge = kind == Kind::Update ? app.lang("MAJ", "Upd.") : kind == Kind::Dlc ? "DLC" :
                            kind == Kind::Demo ? app.lang("Démo", "Demo") : "";
        c.text(72, y + 13, t.name, Body, Text, StartAt, *badge ? 175 : 213);
        if (*badge) c.text(290, y + 13, badge, Tiny, kind == Kind::Dlc ? Grape : Sky, EndAt);
        c.text(381, y + 13, t.error ? "—" : app.lang.sizeText(t.stamp.bytes), Body,
               current || t.selected ? p.accent : Text, EndAt);
    }
}

void emptyView(Canvas& c, const App& app) {
    const auto& p = theme(app);
    const auto err = app.inventoryError(app.tab == Tab::Ctr ? Medium::SD : Medium::Nand);
    c.circle(200, 86, 24, p.surface);
    if (err) c.text(200, 85, "!", Big, Gold, Center);
    else c.mark(200, 86, 29);
    const auto& tr = app.lang;
    const auto title = err == NoSD ? tr("Carte SD absente", "No SD card") :
                       err ? tr("Lecture impossible", "Could not read titles") : app.tab == Tab::Twl ?
                       tr("Aucun DSiWare visible", "No DSiWare titles") :
                       tr("Aucun titre 3DS visible", "No 3DS titles");
    c.text(200, 132, title, Heading, Text, Center);
    if (err) c.text(200, 155, tr("Erreur ", "Error ") + hexCode(err), Body, Gold, Center);
    else c.text(200, 155, app.options.showSystem ?
                tr("Vérifiez le support puis actualisez.", "Check storage and refresh.") :
                tr("Les programmes système sont masqués.", "System titles are hidden."), Body, Muted, Center);
    c.text(200, 181, tr("A   Actualiser", "A   Refresh"), Small, p.accent, Center);
}

void libraryTop(Canvas& c, const App& app) {
    const auto& p = theme(app);
    auto color = p.accent;
    c.rect(0, 0, c.w, c.h, p.bg);
    header(c, app);
    if (!app.current()) emptyView(c, app);
    else if (app.options.layout == Layout::Grid) grid(c, app);
    else list(c, app);
    c.rect(0, 214, c.w, 26, p.bar);
    c.rect(0, 214, c.w, 1, p.line);
    const auto selected = app.picked();
    const auto errorSD = app.inventoryError(Medium::SD);
    const auto errorNand = app.inventoryError(Medium::Nand);
    if (errorSD || errorNand) {
        auto label = std::string(errorSD ? "SD" : "NAND") + app.lang(" indisponible  ", " unavailable  ") +
                     hexCode(errorSD ? errorSD : errorNand);
        c.text(14, 227, label, Small, Gold);
    } else if (selected.count) {
        c.round(14, 220, 14, 14, 4, color);
        check(c, 20, 226, Ink);
        c.text(36, 227, std::to_string(selected.count) +
               app.lang(selected.count == 1 ? " sélectionné" : " sélectionnés", " selected") +
               "   ·   " + app.lang.sizeText(selected.bytes), Body, color, StartAt, 226);
    } else {
        auto totals = app.total();
        auto label = std::string(tabName(app.tab)) + "   ·   " + app.lang.sizeText(totals.bytes);
        if (std::any_of(app.visible().begin(), app.visible().end(),
                        [&](std::size_t i) { return app.titles[i].error != 0; })) label += app.lang(" (partiel)", " (partial)");
        c.text(14, 227, label, Body, Muted, StartAt, 239);
    }
    pageDisplay(c, app.page(), app.pages(), color);
}

void tabs(Canvas& c, const App& app) {
    const auto& p = theme(app);
    const auto tab = app.tab;
    c.rect(0, 0, 320, 38, p.bar);
    c.rect(0, 37, 320, 1, p.line);
    const auto color = p.accent;
    for (int i = 0; i < 2; ++i) {
        const bool active = int(tab) == i;
        const int x = i ? 151 : 0, w = i ? 117 : 151;
        if (active) {
            c.rect(x, 0, w, 37, blend(p.bar, color, 18));
            c.round(x + 8, 35, w - 16, 3, 1, color);
        }
        int keyX = i ? 234 : 12;
        c.round(keyX, 10, 21, 17, 5, active ? color : p.line);
        c.text(keyX + 10, 18, i ? "R" : "L", Small, active ? Ink : Text, Center);
        c.text(i ? 165 : 41, 18, tabName(Tab(i)), Strong, active ? Text : Muted);
    }
    c.rect(268, 9, 1, 19, p.line);
    glyphGear(c, 294, 19, Muted, p.bar);
}

void details(Canvas& c, const App& app) {
    const auto& p = theme(app);
    const auto& tr = app.lang;
    const auto* t = app.current();
    if (!t) {
        const auto err = app.inventoryError(app.tab == Tab::Ctr ? Medium::SD : Medium::Nand);
        c.text(160, 76, err ? tr("Inventaire indisponible", "Catalog unavailable") : tr("Bibliothèque vide", "Library empty"), Lead, Text, Center);
        c.text(160, 99, err ? tr("Vérifiez la carte SD et l’accès au service AM.", "Check the SD card and AM service.") :
               tr("Changez d’onglet avec L ou R.", "Use L or R to switch tabs."), Body, Muted, Center, 297);
        return;
    }
    tile(c, 13, 47, 48, *t);
    auto lines = wrap(t->name, Lead, 235);
    c.text(72, lines.second.empty() ? 59 : 53, lines.first, Lead, Text);
    if (!lines.second.empty()) c.text(72, 71, lines.second, Lead, Text);
    const auto key = t->stamp.key;
    const auto type = kindOf(key);
    if (type == Kind::System) caution(c, 56, 53, 10);
    std::string info = std::string(tr.kindName(type)) + "  ·  " + tr.mediumName(key.medium);
    if (!t->error) info += "  ·  v" + std::to_string(t->stamp.version);
    c.text(72, 88, info, Small, type == Kind::System ? Red : app.canPick(*t) ? Muted : Gold, StartAt, 236);
    c.rect(13, 102, 294, 1, p.line);
    c.text(13, 114, t->error ? tr("Inconnu", "Unknown") : tr.sizeText(t->stamp.bytes), Lead,
           p.accent, StartAt, 117);
    c.text(13, 132, t->error ? hexCode(t->error) : tr.blockText(t->stamp.bytes), Small, Muted, StartAt, 117);
    c.rect(137, 108, 1, 29, p.line);
    c.text(152, 113, tr("ID du titre", "Title ID"), Small, Muted);
    c.text(152, 131, idText(key.id), Body, Text, StartAt, 158);
}

void footer(Canvas& c, const App& app) {
    const auto& p = theme(app);
    if (!app.message.empty()) {
        c.text(160, 229, app.message, Tiny, Gold, Center, 310);
        return;
    }
    const auto label = app.lang("Quitter", "Quit");
    const int w = widthOf("START", Tiny) + 10;
    const int x = (320 - w - 6 - widthOf(label, Tiny)) / 2;
    c.round(x, 222, w, 15, 4, p.bar);
    c.text(x + w / 2, 229, "START", Tiny, Muted, Center);
    c.text(x + w + 6, 229, label, Tiny, Muted);
}

void controls(Canvas& c, const App& app) {
    const auto& p = theme(app);
    const Color color = p.accent;
    const auto* t = app.current();
    const auto& tr = app.lang;
    const auto n = app.picked().count;
    if (!t) {
        button(c, 9, 144, 302, 36, color, Ink, "A", tr("Actualiser", "Refresh"));
    } else if (app.canInspectSystem(*t)) {
        button(c, 9, 144, 302, 36, RedBg, Red, "A", tr("Suppression système", "Delete system title"));
        caution(c, 30, 162);
    } else if (!app.canPick(*t)) {
        c.round(9, 144, 302, 36, 8, p.surface);
        lock(c, 31, 161, Gold);
        c.text(160, 161, app.lockReason(*t), Strong, Gold, Center, 231);
    } else {
        button(c, 9, 144, 302, 36, t->selected ? p.pressed : color, t->selected ? color : Ink,
               "A", t->selected ? tr("Désélectionner", "Deselect") : tr("Sélectionner", "Select"));
    }
    button(c, 9, 184, 141, 35, p.surface, Text, "Y", tr.orderName(app.options.order));
    std::string deletion = tr("Supprimer", "Delete");
    if (n) deletion += " (" + std::to_string(n) + ")";
    button(c, 156, 184, 155, 35, n ? RedBg : p.bar, n ? Red : Dim, "X", deletion);
    footer(c, app);
}

} // namespace
} // namespace octet::ui

namespace octet {

void render(Canvas& top, Canvas& bottom, const App& app) {
    if (app.mode == Mode::Scan) {
        splash(top, bottom, app);
    } else if (app.mode == Mode::Browse || app.mode == Mode::Settings) {
        ui::libraryTop(top, app);
        bottom.rect(0, 0, 320, 240, ui::theme(app).bg);
        if (app.mode == Mode::Settings) ui::drawSettings(bottom, app);
        else {
            ui::tabs(bottom, app);
            ui::details(bottom, app);
            ui::controls(bottom, app);
        }
    } else if (app.mode == Mode::Forwarder) ui::drawForwarder(top, bottom, app);
    else ui::drawBatch(top, bottom, app);
}

} // namespace octet
