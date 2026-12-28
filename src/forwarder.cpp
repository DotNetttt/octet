#include "app.hpp"
#include <algorithm>

namespace octet {

std::string forwardError(Error error, Locale tr) {
    switch (error) {
    case NdsUnreadable: return tr("Lecture SD impossible", "Could not read the SD card");
    case NdsInvalid: return tr("Fichier NDS invalide", "Invalid NDS file");
    case NdsPathInvalid: return tr("Chemin trop long ou invalide", "Path too long or invalid");
    case NdsIdTaken: return tr("Identifiant déjà utilisé", "Title ID already in use");
    case NdsNoLoader: return tr("Pack YANBF requis", "YANBF pack required");
    case NdsOutputExists: return tr("Ce CIA existe déjà", "This CIA already exists");
    case NdsWriteFailed: return tr("Écriture SD impossible", "Could not write to the SD card");
    case NdsNoTemplate: return tr("Lanceur indisponible", "Launcher unavailable");
    case NdsTooMany: return tr("Dossier trop grand", "Too many entries in this folder");
    case NdsChanged: return tr("Le fichier NDS a changé", "The NDS file has changed");
    default: return tr("Erreur · ", "Error · ") + hexCode(error);
    }
}

void App::openForwarder() {
    if (!service.forwarders()) {
        notify(forwardError(NdsNoTemplate, lang));
        return;
    }
    forward = {};
    mode = Mode::Forwarder;
    openFolder("/roms/nds");
    if (forward.error == NdsUnreadable) openFolder("/");
}

void App::closeForwarder() {
    bool refresh = forward.changed;
    forward = {};
    mode = Mode::Settings;
    if (refresh) {
        // Refresh once when leaving the browser, even after several installs.
        // Match unchanged stamps so existing selections stay intact.
        revealing = true;
        startScan();
    }
}

void App::openFolder(const std::string& path, const std::string& focus) {
    std::vector<NdsEntry> files;
    forward.error = service.forwarders()->list(path, files);
    if (forward.error && !forward.folder.empty() && path != "/") return;
    forward.files = std::move(files);
    forward.folder = path;
    forward.cursor = 0;
    for (unsigned i = 0; i < forward.files.size(); ++i)
        if (forward.files[i].name == focus) forward.cursor = i;
}

void App::browseFiles(const Input& in) {
    const bool back = (in.down & B) || in.tap(0, 204, 148, 36);
    if (in.down & Select || in.tap(183, 204, 137, 36)) {
        closeForwarder();
        return;
    }
    if (forward.step == ForwardStep::Writing) {
        if (back) forward.step = ForwardStep::Confirm;
        return;
    }
    if (forward.step == ForwardStep::Result || forward.step == ForwardStep::Confirm) {
        if (back || (forward.step == ForwardStep::Result &&
                     ((in.down & A) || in.tap(10, 151, 300, 45)))) {
            forward.step = ForwardStep::Files;
            forward.error = 0;
            forward.game = {};
        } else if (forward.step == ForwardStep::Confirm) {
            const bool direct = (in.down & X) || in.tap(10, 150, 300, 44);
            const bool save = (in.down & A) || in.tap(10, 99, 300, 44);
            if (!direct && !save) return;
            if (direct && !forward.game.loaderReady) forward.error = NdsNoLoader;
            else if (!direct && forward.game.exported) forward.error = NdsOutputExists;
            else {
                forward.install = direct;
                forward.error = 0;
                forward.step = ForwardStep::Writing;
            }
        }
        return;
    }
    if (back) {
        if (forward.folder == "/") closeForwarder();
        else {
            const auto slash = forward.folder.rfind('/');
            openFolder(slash ? forward.folder.substr(0, slash) : "/",
                       forward.folder.substr(slash + 1));
        }
        return;
    }
    const auto count = unsigned(forward.files.size());
    if (!count) return;
    const auto nav = in.down | in.repeat;
    auto& cursorIndex = forward.cursor;
    const bool touched = in.tap(6, FilesTop, 308, FileRow * FilesPerPage);
    if (touched) {
        const unsigned row = forward.first() + (in.y - FilesTop) / FileRow;
        if (row >= count) return;
        cursorIndex = row;
    }
    if (touched || (in.down & A)) {
        const auto& file = forward.files[cursorIndex];
        const auto path = forward.folder + (forward.folder == "/" ? "" : "/") + file.name;
        if (file.directory) openFolder(path);
        else {
            forward.error = service.forwarders()->inspect(path, forward.game);
            if (!forward.error) forward.step = ForwardStep::Confirm;
        }
    } else if (nav) {
        forward.error = 0;
        if (nav & Down) cursorIndex = (cursorIndex + 1) % count;
        else if (nav & Up) cursorIndex = (cursorIndex + count - 1) % count;
        else if (nav & (Left | L | PrevPage))
            cursorIndex = cursorIndex >= FilesPerPage ? cursorIndex - FilesPerPage : 0;
        else if (nav & (Right | R | NextPage))
            cursorIndex = std::min(cursorIndex + FilesPerPage, count - 1);
    }
}

void App::createForwarder() {
    if (mode != Mode::Forwarder || forward.step != ForwardStep::Writing) return;
    forward.error = service.forwarders()->create(forward.game, forward.install);
    if (!forward.error && forward.install) forward.changed = true;
    forward.step = ForwardStep::Result;
    dirty = true;
}

} // namespace octet
