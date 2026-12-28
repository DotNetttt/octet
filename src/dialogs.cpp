#include "ui.hpp"
#include <algorithm>

namespace octet::ui {

void drawSettings(Canvas& c, const App& app) {
    const auto& p = theme(app);
    const auto& tr = app.lang;
    const auto color = accent(app);
    c.rect(0, 0, c.w, 29, p.bar);
    glyphGear(c, 21, 14, color, p.bar);
    c.text(42, 14, tr("Paramètres", "Settings"), Lead, Text);
    c.text(305, 14, tr("Fermer", "Close"), Small, Muted, EndAt);
    const char* labels[] = {
        tr("Programmes système", "System titles"), tr("Affichage", "View"),
        tr("Tri des titres", "Sort by"), tr("Langue", "Language"),
        tr("Couleur d’accent", "Accent color"), tr("Cocher la page", "Select page"),
        tr("Actualiser les titres", "Refresh titles"), tr("Créer un forwarder NDS", "Create NDS forwarder")
    };
    static_assert(sizeof(labels) / sizeof(labels[0]) == SettingsCount);
    for (unsigned i = 0; i < SettingsCount; ++i) {
        const int y = SettingsTop + SettingsRow * i, mid = y + SettingsRow / 2;
        const bool active = app.setting == i;
        if (active) {
            c.round(8, y, 304, SettingsRow - 1, 6, p.highlight);
            c.round(8, y + 4, 3, SettingsRow - 9, 1, color);
        } else if (i + 1 < SettingsCount) c.rect(15, y + SettingsRow - 1, 290, 1, p.bar);
        c.text(19, mid, labels[i], Strong, active ? color : Text);
        switch (i) {
        case 0:
            caution(c, 235, mid, 8);
            c.round(264, mid - 8, 36, 17, 8, app.options.showSystem ? color : p.line);
            c.circle(app.options.showSystem ? 291 : 272, mid, 6, app.options.showSystem ? Ink : Text);
            break;
        case 1:
            c.text(299, mid, app.options.layout == Layout::Grid ? tr("Grille", "Grid") :
                   tr("Liste", "List"), Body, Muted, EndAt);
            break;
        case 2: c.text(299, mid, tr.orderName(app.options.order), Body, Muted, EndAt); break;
        case 3: c.text(299, mid, tr.languageName(app.options.language), Body, Muted, EndAt); break;
        case 4: {
            const auto label = tr.paletteName(app.options.palette);
            int x = 299 - widthOf(label, Body) - 13;
            c.circle(x - 11, mid, 6, theme(app.options.palette, Tab::Ctr).accent);
            c.circle(x, mid, 6, theme(app.options.palette, Tab::Twl).accent);
            c.text(299, mid, label, Body, color, EndAt);
            break;
        }
        case 5:
            c.round(282, mid - 7, 15, 15, 4, color);
            check(c, 289, mid, Ink);
            break;
        case 6:
        case 7:
            c.text(299, mid, "A", Strong, color, EndAt);
            break;
        }
    }
    c.rect(0, 215, 320, 25, p.bar);
    const char* help[] = {
        tr("Risque de blocage de la console", "Risk of disabling the console"),
        tr("Grille d’icônes ou liste des tailles", "Icon grid or list with sizes"),
        tr("Nom ou taille installée", "Name or installed size"),
        tr("Système, français, anglais", "System, French, English"),
        tr("A pour changer de palette", "Press A to change palette"),
        tr("Titres système exclus", "Excludes system titles"),
        tr("Les sélections seront vidées", "Clears your selections"),
        tr("Raccourci HOME depuis la SD", "HOME shortcut from SD")
    };
    if (!app.message.empty()) c.text(160, 227, app.message, Tiny, Gold, Center, 306);
    else {
        c.text(12, 227, help[app.setting], Small, app.setting ? Muted : Red, StartAt, 228);
        c.text(306, 227, tr("B  Retour", "B  Back"), Small, Text, EndAt);
    }
}

namespace {

const char* status(Outcome outcome, const Locale& tr) {
    switch (outcome) {
    case Outcome::Waiting: return tr("En attente", "Waiting");
    case Outcome::Interrupted: return tr("Non traité", "Skipped");
    case Outcome::Refused: return tr("Refusé", "Refused");
    case Outcome::Failed: return tr("Échec", "Failed");
    case Outcome::Requested: return tr("À vérifier", "Checking");
    case Outcome::Removed: return tr("Supprimé", "Deleted");
    case Outcome::StillThere: return tr("Toujours présent", "Still installed");
    case Outcome::Unverified: return tr("Non vérifié", "Unverified");
    }
    return "";
}

void progress(Canvas& c, const Theme& p, int y, unsigned done, unsigned count, Color color) {
    c.round(24, y, 272, 9, 4, p.line);
    if (count) c.round(24, y, std::min(done, count) * 272 / count, 9, 4, color);
}

void systemSummary(Canvas& c, const App& app) {
    const auto& p = theme(app);
    const auto& tr = app.lang;
    const auto& target = app.batch.front();
    c.rect(0, 0, 400, 240, p.bg);
    c.rect(0, 0, 400, 34, RedBg);
    caution(c, 22, 17, 11);
    c.text(43, 16, tr("Titre système", "System title"), Lead, Red);
    c.text(384, 16, tabName(app.tab), Body, Text, EndAt);
    const auto lines = wrap(target.name, Heading, 365);
    c.text(200, lines.second.empty() ? 67 : 56, lines.first, Heading, Text, Center);
    if (!lines.second.empty()) c.text(200, 78, lines.second, Heading, Text, Center);
    c.round(17, 101, 366, 80, 10, p.bar);
    c.text(200, 121, tr("ID du titre", "Title ID"), Small, Muted, Center);
    c.text(200, 150, idText(target.stamp.key.id), Big, Text, Center);
    c.text(200, 207, "NAND     ·     " + tr.sizeText(target.stamp.bytes) + "     ·     v" +
           std::to_string(target.stamp.version), Strong, Red, Center);
}

void reviewList(Canvas& top, const App& app, Color color) {
    const auto& p = theme(app);
    if (app.systemReview() && app.mode == Mode::Review) {
        systemSummary(top, app);
        return;
    }
    const auto& tr = app.lang;
    top.rect(0, 0, 400, 240, p.bg);
    top.rect(0, 0, 400, 33, p.bar);
    if (app.systemReview()) caution(top, 21, 16, 11);
    else top.mark(21, 16, 22);
    const char* title = app.mode == Mode::Report ? tr("Bilan", "Results") :
                        app.mode == Mode::Review ? tr("Titres sélectionnés", "Selected titles") :
                        tr("Suppression", "Deleting");
    top.text(41, 15, title, Lead, Text);
    top.text(386, 16, tabName(app.tab), Body, color, EndAt);
    const unsigned start = app.reviewPage * ReviewPage;
    for (unsigned i = 0; i < ReviewPage && start + i < app.batch.size(); ++i) {
        const auto& entry = app.batch[start + i];
        int y = 38 + 43 * i;
        auto kind = kindOf(entry.stamp.key);
        const bool pending = entry.outcome == Outcome::Waiting;
        const bool busy = app.mode == Mode::Removing && start + i == app.processed;
        const bool done = entry.outcome == Outcome::Removed || entry.outcome == Outcome::Requested;
        const auto foreground = busy ? p.accent : pending ? Muted : done ? accent(app) :
                                entry.outcome == Outcome::Interrupted ? Dim : Gold;
        top.round(9, y, 382, 40, 6, busy ? p.surface : p.bar);
        top.text(17, y + 11, entry.name, Strong, Text, StartAt, 255);
        top.text(382, y + 11, tr.sizeText(entry.stamp.bytes), Body, Text, EndAt);
        auto info = idText(entry.stamp.key.id) + "   " +
                    (entry.error ? hexCode(entry.error) : tr.kindName(kind));
        top.text(17, y + 29, info, Tiny, Muted, StartAt, 237);
        top.text(382, y + 29, busy ? tr("En cours", "Deleting") :
                 app.mode == Mode::Review ? tr.mediumName(entry.stamp.key.medium) : status(entry.outcome, tr),
                 Small, foreground, EndAt, 122);
    }
    top.rect(0, 214, 400, 26, p.bar);
    top.text(14, 227, app.reviewPages() > 1 ? tr("L / R   Changer de page", "L / R   Change page") :
             tr.titleCount(app.batch.size()), Small, Muted);
    pageDisplay(top, app.reviewPage, app.reviewPages(), color);
}

void reviewButtons(Canvas& c, const App& app) {
    const auto& p = theme(app);
    const bool report = app.mode == Mode::Report;
    button(c, 12, 182, 296, 40, p.surface, Text, report ? "A" : "B",
           report ? app.lang("Fermer", "Close") : app.lang("Annuler", "Cancel"));
}

void warning(Canvas& c, const App& app) {
    const auto& tr = app.lang;
    const bool system = app.systemReview();
    if (system) {
        caution(c, 26, 22, 13);
        c.text(171, 21, tr("Suppression système", "Delete system title"), Heading, Red, Center);
        c.round(12, 44, 296, 76, 8, RedBg);
        c.text(160, 59, tr("La console risque de ne plus démarrer.", "The console may no longer boot."),
               Strong, Text, Center, 283);
        c.text(160, 82, tr("Vérifiez l’ID et votre copie de la NAND.", "Check the ID and your NAND backup."),
               Body, Text, Center, 282);
        c.text(160, 103, tr("Cette action est irréversible.", "This cannot be undone."), Body, Red, Center);
    } else {
        Bytes total = 0;
        for (const auto& entry : app.batch) total += entry.stamp.bytes;
        c.text(160, 23, tr("Confirmer la suppression", "Confirm deletion"), Heading, Text, Center);
        c.text(160, 49, tr.titleCount(app.batch.size()) + "   ·   " + tr.sizeText(total), Lead, Red, Center);
        c.round(12, 66, 296, 52, 8, RedBg);
        c.text(160, 81, tr("Les sauvegardes peuvent être perdues.", "Save data may be lost."), Body, Text, Center, 281);
        c.text(160, 101, tr("Faites une copie avant de continuer.", "Back up your saves first."), Small, Red, Center);
    }
    const auto instruction = system ? tr("Maintenez L + R + X pendant 5 s", "Hold L + R + X for 5 seconds") :
                                      tr("Maintenez A + X pendant 2 s", "Hold A + X for 2 seconds");
    c.text(160, 138, app.armed ? instruction : tr("Relâchez les touches", "Release all buttons"), Strong,
           app.armed ? Text : Gold, Center);
    progress(c, theme(app), 156, app.holdMs, app.holdDuration(), Red);
    reviewButtons(c, app);
}

void report(Canvas& c, const App& app) {
    const auto& tr = app.lang;
    auto totals = app.confirmed();
    bool success = totals.count == app.batch.size();
    c.text(160, 25, success ? tr("Suppression terminée", "Deletion complete") :
           tr("Vérifiez le bilan", "Check the results"), Heading, Text, Center);
    c.text(160, 69, std::to_string(totals.count) + " / " + std::to_string(app.batch.size()),
           Big, success ? accent(app) : Gold, Center);
    c.text(160, 96, totals.count == 1 ? tr("titre supprimé", "title deleted") :
           tr("titres supprimés", "titles deleted"), Body, Muted, Center);
    c.text(160, 130, tr("Taille cumulée  ·  ", "Total size  ·  ") + tr.sizeText(totals.bytes), Strong, Text, Center);
    c.text(160, 154, success ? tr("Liste actualisée", "Library refreshed") :
           tr("Détails par titre sur l’écran supérieur", "See the top screen for details"),
           Small, success ? accent(app) : Gold, Center);
    reviewButtons(c, app);
}

} // namespace

void drawBatch(Canvas& top, Canvas& bottom, const App& app) {
    const auto& p = theme(app);
    const auto& tr = app.lang;
    const bool isReport = app.mode == Mode::Report;
    reviewList(top, app, isReport ? accent(app) : Red);
    bottom.rect(0, 0, 320, 240, p.bg);
    if (isReport) report(bottom, app);
    else if (app.mode == Mode::Review) warning(bottom, app);
    else {
        bottom.text(160, 29, tr("Suppression en cours", "Deleting titles"), Heading, Text, Center);
        bottom.text(160, 64, app.batch[app.processed].name, Strong, accent(app), Center, 293);
        bottom.text(160, 91, std::to_string(app.processed + 1) + " / " +
                    std::to_string(app.batch.size()), Body, Muted, Center);
        progress(bottom, p, 110, app.processed, app.batch.size(), accent(app));
        bottom.text(160, 149, tr("Ne retirez pas la carte SD.", "Keep the SD card inserted."), Body, Gold, Center);
        button(bottom, 14, 182, 292, 40, p.surface, Text, "B", tr("Maintenir pour arrêter le lot", "Hold to stop after this title"));
    }
}

} // namespace octet::ui

namespace octet {

void splash(Canvas& top, Canvas& bottom, const App& app) {
    using namespace ui;
    const auto& p = theme(app);
    const auto& tr = app.lang;
    const auto count = app.scanCount();
    const unsigned done = app.scanProgress();
    top.gradient(0, 0, 400, 240, p.surface, p.bg);
    top.mark(200, 92, 63);
    top.text(200, 146, "Octet", Big, Text, Center);
    top.text(200, 174, tr("Gestionnaire de titres", "Title manager"), Body, Muted, Center);
    bottom.rect(0, 0, 320, 240, p.bg);
    bottom.text(160, 89, app.readingIcons() ? tr("Lecture des noms et icônes", "Reading names and icons") :
                tr("Lecture des titres installés", "Reading installed titles"), Lead, Text, Center);
    progress(bottom, p, 116, done, count, accent(app));
    if (count) bottom.text(160, 145, std::to_string(done) + " / " + std::to_string(count),
                           Body, Muted, Center);
}

} // namespace octet
