#include "ui.hpp"
#include <algorithm>

namespace octet::ui {
namespace {

void pathLines(Canvas& c, int y, const std::string& path, Color color) {
    auto lines = wrap("sd:" + path, Body, c.w - 42);
    c.text(21, y, lines.first, Body, color, StartAt, c.w - 42);
    c.text(21, y + 18, lines.second, Body, color, StartAt, c.w - 42);
}

void folderGlyph(Canvas& c, int x, int y, Color color) {
    c.round(x, y - 6, 8, 5, 2, color);
    c.round(x, y - 4, 17, 11, 2, color);
}

void fileList(Canvas& top, Canvas& c, const App& app) {
    const auto& f = app.forward;
    const auto& p = theme(app);
    const auto tr = app.lang;
    const auto count = unsigned(f.files.size());
    top.round(10, 44, 380, 106, 10, p.bar);
    top.text(21, 61, tr("DOSSIER", "FOLDER"), Tiny, p.accent);
    pathLines(top, 83, f.folder, Text);
    top.rect(21, 114, 358, 1, p.line);
    if (count) top.text(21, 131, f.files[f.cursor].name, Strong, Text, StartAt, 358);
    if (f.error) {
        caution(top, 25, 173);
        top.text(45, 173, forwardError(f.error, tr), Strong, Red, StartAt, 341);
    } else {
        top.text(16, 173, tr("Choisis un fichier .nds sur la carte SD.",
                             "Choose an .nds file on the SD card."), Strong, Text);
    }
    top.text(16, 195, tr("Le fichier devra rester au même endroit.",
                         "Keep the file at this location after creating the shortcut."), Small, Muted, StartAt, 368);
    top.text(16, 227, tr("L / R   Changer de page", "L / R   Change page"), Small, Muted);
    pageDisplay(top, f.cursor / FilesPerPage, (count + FilesPerPage - 1) / FilesPerPage, p.accent);

    c.text(13, 15, tr("Carte SD", "SD card"), Lead, Text);
    c.text(306, 15, tr("A  Ouvrir", "A  Open"), Small, p.accent, EndAt);
    if (!count) {
        c.text(160, 107, tr("Aucun fichier .nds", "No .nds files"), Strong, Muted, Center);
        c.text(160, 130, tr("B pour remonter", "Press B to go up"), Body, Dim, Center);
    }
    const auto end = std::min(f.first() + FilesPerPage, count);
    for (unsigned i = f.first(); i < end; ++i) {
        const auto& file = f.files[i];
        const int y = FilesTop + int(i - f.first()) * FileRow;
        const bool active = i == f.cursor;
        if (active) c.round(6, y, 308, FileRow - 1, 6, p.highlight);
        if (file.directory) folderGlyph(c, 17, y + 13, Gold);
        else {
            c.round(18, y + 5, 15, 17, 3, p.accent);
            for (int j = 0; j < 3; ++j) c.rect(21 + j * 3, y + 5, 1, 5, p.bar);
            c.rect(22, y + 14, 7, 4, p.bar);
        }
        c.text(45, y + 13, file.name, active ? Strong : Body, active ? p.accent : Text, StartAt, 259);
    }
}

void details(Canvas& top, Canvas& c, const App& app) {
    const auto& f = app.forward;
    const auto& g = f.game;
    const auto& p = theme(app);
    const auto tr = app.lang;
    top.round(10, 44, 380, 84, 10, p.bar);
    if (g.icon) top.icon(20, 54, 64, *g.icon, 7);
    else top.mark(52, 86, 51);
    top.text(98, 66, g.name(tr), Lead, Text, StartAt, 280);
    top.text(98, 88, "Nintendo DS   ·   " + tr.sizeText(g.bytes), Body, Muted, StartAt, 280);
    top.text(98, 108, idText(g.id), Small, p.accent);
    top.text(21, 150, tr("FICHIER SOURCE", "SOURCE FILE"), Tiny, Muted);
    pathLines(top, 171, g.path, Text);
    top.text(21, 224, tr("Le raccourci pointe vers le fichier sur la SD.",
                         "The shortcut links to your file on the SD card."), Small, Muted, StartAt, 364);

    if (f.step == ForwardStep::Confirm) {
        c.text(13, 15, tr("Installer le raccourci", "Install shortcut"), Lead, Text);
        c.text(160, 55, tr("Ajouter cette icône au menu HOME ?", "Add this icon to the HOME Menu?"),
               Strong, Text, Center, 300);
        c.round(10, 75, 300, 59, 8, p.bar);
        if (g.setupBytes) {
            c.text(160, 92, tr("Configuration automatique", "Automatic setup"), Strong, p.accent, Center);
            c.text(160, 115, tr.sizeText(g.setupBytes) + tr(" à ajouter sur la SD", " to add to the SD card"),
                   Small, Muted, Center, 285);
        } else {
            c.text(160, 92, tr("Carte SD prête", "SD card ready"), Strong, p.accent, Center);
            c.text(160, 115, tr("Tes fichiers DS seront conservés.", "Existing DS files will be kept."),
                   Small, Muted, Center, 285);
        }
        button(c, 10, 149, 300, 45, p.accent, Ink, "A", tr("Installer", "Install"));
    } else if (f.step == ForwardStep::Writing) {
        c.text(13, 15, tr("Installation", "Installation"), Lead, Text);
        c.text(160, 95, g.setupBytes ? tr("Préparation de la SD…", "Preparing the SD card…") :
               tr("Installation…", "Installing…"), Lead, p.accent, Center);
        c.text(160, 123, tr("Garde la carte SD insérée.", "Keep the SD card inserted."), Body, Muted, Center);
    } else {
        c.text(13, 15, tr("Résultat", "Result"), Lead, Text);
        if (f.error) {
            c.text(160, 57, forwardError(f.error, tr), Lead, Red, Center, 300);
            c.text(160, 85, hexCode(f.error), Small, Dim, Center);
            c.text(160, 111, tr("Vérifie la SD et réessaie.", "Check the SD card and retry."), Body, Muted, Center);
        } else {
            c.text(160, 57, tr("Raccourci installé", "Shortcut installed"), Lead, p.accent, Center);
            c.text(160, 88, tr("Retrouve l’icône sur le menu HOME.", "Find the icon on the HOME Menu."),
                   Body, Text, Center, 299);
            c.text(160, 113, tr("Gère le raccourci dans DSiWare.", "Manage the shortcut in DSiWare."),
                   Small, Muted, Center, 299);
        }
        button(c, 10, 151, 300, 45, p.accent, Ink, "A", tr("Parcourir la SD", "Browse SD card"));
    }
}

} // namespace

void drawForwarder(Canvas& top, Canvas& c, const App& app) {
    const auto& p = theme(app);
    for (auto* screen : {&top, &c}) {
        screen->rect(0, 0, screen->w, 240, p.bg);
        screen->rect(0, 0, screen->w, 31, p.bar);
    }
    top.mark(24, 16, 20);
    top.text(45, 15, app.lang("Forwarder NDS", "NDS forwarder"), Lead, Text);
    top.text(384, 15, "Octet", Strong, p.accent, EndAt);
    if (app.forward.step == ForwardStep::Files) fileList(top, c, app);
    else details(top, c, app);
    if (app.forward.step != ForwardStep::Writing) {
        c.rect(0, 205, 320, 35, p.bar);
        c.text(14, 222, app.lang("B  Retour", "B  Back"), Small, Text);
        c.text(306, 222, app.lang("SELECT  Fermer", "SELECT  Close"), Small, Muted, EndAt);
    }
}

} // namespace octet::ui
