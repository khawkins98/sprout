#include "secure.h"
#include "identity.h"
#include "glue.h"
#include "windows.h"
#include "appearance.h"
#include "updates.h"
#include <monocypher.h>
#include <string.h>

Panel panel;
bool quitting;
static bool networkChanged, stopping;

void reset_keys(void) {
    cancel_update();
    secure_teardown();
    panel.problem = load_settings();
    panel.phase = panel.problem ? SetupFailure : AskControl;
}

int prepare_keys(bool replace) {
    if (panel.phase == Serving || (!replace && panel.phase == SetupFailure))
        return NoState;
    if (!replace && has_certificate())
        return 0;
    if (!stored_keys())
        return NoState;
    cancel_update();
    if (replace) {
        /* Only OK commits the draft. Cancel reloads the original profile. */
        Options saved = options;
        secure_teardown();
        options = saved;
        crypto_wipe(&saved, sizeof saved);
    }
    int err = secure_setup();
    if (err)
        reset_keys();
    else if (replace) {
        panel.problem = 0;
        panel.phase = AskControl;
    }
    return err;
}
void stop_server(void) {
    if (remote_consent())
        stopping = true;
}

bool remote_consent(void) {
    return panel.phase == Serving && !networkChanged && !stopping && !quitting;
}
uint32_t activity_clock(void) {
    uint32_t now;
    GetDateTime(&now);
    return now;
}
static void start_server(void) {
    if (quitting || (panel.phase != AskControl && panel.phase != Paused))
        return;
    if (!valid_options(&options) || (options.https && !has_certificate())) {
        panel.problem = NoState;
        panel.phase = SetupFailure;
    } else {
        panel.problem = start_listener();
        if (panel.problem) {
            stop_listener();
            panel.phase = Paused;
        } else {
            panel.phase = Serving;
        }
    }
    panel_changed();
}

void primary_action(void) {
    if (panel.phase == Serving) {
        stop_server();
        return;
    }
    ProcessSerialNumber me, front;
    if (!GetCurrentProcess(&me) && !GetFrontProcess(&front) && !memcmp(&me, &front, sizeof me))
        start_server();
}

static pascal OSErr quit_event(const AppleEvent *event, AppleEvent *reply, int32_t ref) {
    (void)event;
    (void)reply;
    (void)ref;
    quitting = true;
    return noErr;
}

/* Only the outer loop can lend the MCP buffers to a system task,
   during WaitNextEvent or the standard Save dialog. */
static volatile bool waiting;
static volatile uint32_t wait_started;
bool modal_service;
static uint32_t modal_start;
uint32_t modal_elapsed(void) {
    return TickCount() - modal_start;
}
void modal_wait(bool active) {
    if (active)
        wait_started = TickCount();
    waiting = active;
}
/* Called by the deferred timer and checked again at task time. A task
   queued in a previous wait must never interrupt an ordinary request. */
bool modal_due(void) {
    /* SimpleText save alerts can yield only once per second. */
    return waiting && (uint32_t)(TickCount() - wait_started) >= 90;
}
void modal_poll(void *unused) {
    (void)unused;
    if (!modal_due() || modal_service || !remote_consent())
        return;
    waiting = false;
    modal_start = TickCount();
    modal_service = true;
    if (!address_current())
        networkChanged = true;
    else
        serve_once();
    modal_service = false;
    waiting = true;
}

static void events(int ticks, bool idle) {
    if (modal_service) {
        /* Do not dispatch the foreground application's events. Give
           interrupts a tick for cursor motion or flow control. */
        if (ticks) {
            LONGINT end;
            Delay(1, &end);
        }
        return;
    }
    EventRecord event;
    if (idle)
        modal_wait(true);
    bool got = WaitNextEvent(everyEvent, &event, ticks, NULL);
    modal_wait(false);
    /* Revoke immediately, even when called from a nested Toolbox operation.
       Close the transport only after its stack has unwound. */
    static uint32_t checked;
    if (remote_consent() && (uint32_t)(TickCount() - checked) >= 60) {
        checked = TickCount();
        if (!address_current())
            networkChanged = true;
    }
    if (got && !quitting) {
        if (event.what == kHighLevelEvent)
            AEProcessAppleEvent(&event);
        else
            window_event(&event);
    }
    if (!quitting)
        refresh_windows();
}
void pump(int ticks) {
    events(ticks, false);
}
void idle_pump(int ticks) {
    events(ticks, true);
}
int main(void) {
    /* The default stack is too small for some scripting additions. "the clipboard"
       overran it and stopped the whole Mac. */
    SetApplLimit((Ptr)GetApplLimit() - 128 * 1024L);
    MaxApplZone();
    init_appearance();
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, NewAEEventHandlerUPP(quit_event), 0,
                          false);
    panel.problem = load_settings();
    panel.phase = panel.problem ? SetupFailure : AskControl;
    activity_open();
    load_updates();
    if (!open_windows())
        return 1;
    /* One attempt per actual launch, including Finder Startup Items.
       Stop and interface changes still require a local restart. */
    if (options.autoStart && panel.phase == AskControl)
        start_server();
    uint32_t last = 0;
    while (!quitting) {
        idle_pump(update_busy() ? 1 : !remote_consent() ? 30 : (uint32_t)(TickCount() - last) < 90 ? 1 : 10);
        if (!quitting)
            poll_update();
        if (remote_consent()) {
            unsigned long before = accepted + rejected;
            expire_upload();
            serve_once();
            if (before != accepted + rejected)
                last = TickCount();
        }
        if ((networkChanged || stopping) && !quitting) {
            stop_listener();
            discard_upload();
            panel.phase = networkChanged ? Paused : AskControl;
            networkChanged = stopping = false;
            panel.problem = 0;
            panel_changed();
        }
    }
    cancel_update();
    stop_listener();
    secure_teardown();
    activity_close();
    close_windows();
    return 0;
}
