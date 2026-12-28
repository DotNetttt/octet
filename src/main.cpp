#include "console.hpp"
#include "draw.hpp"
#include <3ds.h>
#include <atomic>

namespace {
using namespace octet;
std::atomic<bool> interrupted{false};

void onApt(APT_HookType event, void*) {
    if (event == APTHOOK_ONSUSPEND || event == APTHOOK_ONSLEEP ||
        event == APTHOOK_ONWAKEUP || event == APTHOOK_ONRESTORE)
        interrupted.store(true, std::memory_order_relaxed);
}

std::uint64_t millis() {
    return svcGetSystemTick() / (SYSCLOCK_ARM11 / 1000);
}

unsigned buttons(u32 raw) {
    unsigned mapped = 0;
    if (raw & KEY_A) mapped |= A;
    if (raw & KEY_B) mapped |= B;
    if (raw & KEY_X) mapped |= X;
    if (raw & KEY_Y) mapped |= Y;
    if (raw & KEY_L) mapped |= L;
    if (raw & KEY_R) mapped |= R;
    if (raw & KEY_UP) mapped |= Up;
    if (raw & KEY_DOWN) mapped |= Down;
    if (raw & KEY_LEFT) mapped |= Left;
    if (raw & KEY_RIGHT) mapped |= Right;
    if (raw & KEY_START) mapped |= Start;
    if (raw & KEY_SELECT) mapped |= Select;
    if (raw & KEY_ZL) mapped |= PrevPage;
    if (raw & KEY_ZR) mapped |= NextPage;
    return mapped;
}

Input poll() {
    hidScanInput();
    const u32 down = hidKeysDown();
    Input in{buttons(down), buttons(hidKeysHeld()),
             buttons(hidKeysDownRepeat()) & (Up | Down | Left | Right)};
    static int originX = -1, originY = 0, lastX = 0, lastY = 0;
    in.touching = (hidKeysHeld() & KEY_TOUCH) != 0;
    if (in.touching || (down & KEY_TOUCH)) {
        touchPosition touch{};
        hidTouchRead(&touch);
        lastX = touch.px;
        lastY = touch.py;
        if (down & KEY_TOUCH) {
            in.x = lastX;
            in.y = lastY;
            originX = in.y >= 40 && in.y <= 140 ? in.x : -1;
            originY = in.y;
        }
    } else if (originX >= 0) {
        if (lastY > originY - 38 && lastY < originY + 38) {
            if (lastX <= originX - 40) in.swipe = 1;
            if (lastX >= originX + 40) in.swipe = -1;
        }
        originX = -1;
    }
    return in;
}

void present(const App& app) {
    Canvas top(reinterpret_cast<Pixel*>(gfxGetFramebuffer(GFX_TOP, GFX_LEFT, nullptr, nullptr)), 400);
    Canvas bottom(reinterpret_cast<Pixel*>(gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, nullptr, nullptr)), 320);
    render(top, bottom, app);
    gfxFlushBuffers();
    gfxSwapBuffers();
}

void run() {
    ConsoleService service;
    App app(service, service.load());
    aptHookCookie hook{};
    aptHook(&hook, onApt, nullptr);
    hidSetRepeatParameters(20, 6);
    present(app);
    gspWaitForVBlank();
    app.startScan();
    std::uint64_t lastScanFrame = 0, nextOperation = 0;

    while (aptMainLoop() && !app.quit) {
        const auto input = poll();
        if (interrupted.exchange(false, std::memory_order_relaxed)) {
            app.suspend();
            continue;
        }
        const bool removing = app.mode == Mode::Removing;
        const bool writing = app.mode == Mode::Forwarder && app.forward.step == ForwardStep::Writing;
        app.input(input, millis());
        if (app.quit) break;

        if (app.mode == Mode::Scan) {
            // Time-slice the inventory so START, HOME and sleep remain responsive.
            const auto deadline = millis() + 11;
            do { app.scanOne(); } while (app.mode == Mode::Scan && millis() < deadline);
            if (millis() - lastScanFrame >= 100) {
                lastScanFrame = millis();
                app.dirty = true;
            }
        } else if (app.mode == Mode::Browse || app.mode == Mode::Settings) {
            // Spend idle time prefetching off-screen names and icons. Input
            // and animations get a chance to run between individual reads.
            const auto deadline = millis() + 10;
            if (!input.down && !input.repeat && !input.touching)
                while (app.preloadOne() && millis() < deadline) {}
        }
        if (app.dirty) {
            present(app);
            app.afterFrame();
            gspWaitForVBlank();
        } else if (app.mode != Mode::Scan) {
            // Between progress frames a long scan can continue immediately.
            // Still poll for START and APT events after each time slice.
            gspWaitForVBlank();
        }

        // Present the activity screen before writing, and recheck for HOME or
        // lid events. A fresh confirmation is required after a suspension.
        if (writing && app.mode == Mode::Forwarder && app.forward.step == ForwardStep::Writing &&
            !interrupted.load(std::memory_order_relaxed)) {
            const bool home = aptIsHomeAllowed(), sleep = aptIsSleepAllowed();
            aptSetHomeAllowed(false);
            aptSetSleepAllowed(false);
            app.createForwarder();
            aptSetSleepAllowed(sleep);
            aptSetHomeAllowed(home);
        }

        // No callback can jump directly from touch or startup into uninstallation.
        // Return to the event loop after every individual AM operation.
        if (removing && app.mode == Mode::Removing && millis() >= nextOperation &&
            !interrupted.load(std::memory_order_relaxed)) {
            const bool home = aptIsHomeAllowed(), sleep = aptIsSleepAllowed();
            aptSetHomeAllowed(false);
            aptSetSleepAllowed(false);
            app.removeNext();
            aptSetSleepAllowed(sleep);
            aptSetHomeAllowed(home);
            // Leave time to see the next name and cancel even after a slow AM call.
            nextOperation = millis() + 250;
        }
    }
    aptUnhook(&hook);
}

} // namespace

int main() {
    gfxInitDefault();
    run();
    gfxExit();
    return 0;
}
