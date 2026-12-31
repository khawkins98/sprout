/* Synthetic UI fixture. It never opens a supplied document or clipboard. */
#include <Multiverse.h>
#include <stdio.h>
#include <string.h>
static WindowPtr w;
#ifdef SECURE_FIXTURE
static DialogPtr dialog;
static void toggle_dialog(void) {
    if (dialog) {
        DisposeDialog(dialog);
        dialog = NULL;
        SelectWindow(w);
    } else
        dialog = GetNewDialog(129, NULL, (WindowPtr)-1);
}
#endif
static int launched, opened, mark, clicked, dragged, enter, typed;
static bool stopped, down_click, down_drag;
static void update_title(void) {
    Str255 t;
    t[0] = snprintf((char *)t + 1, 254, "Fixture O%d D%d M%d C%d G%d K%d T%d", launched, opened, mark,
                    clicked, dragged, enter, typed);
    SetWTitle(w, t);
}
static pascal OSErr event(const AppleEvent *e, AppleEvent *reply, int32_t id) {
    (void)reply;
    if (id == 'quit')
        stopped = true;
    if (id == 'oapp')
        launched++;
    if (id == 'odoc') {
        AEDesc list = {0};
        int32_t count = 0;
        if (!AEGetParamDesc((AppleEvent *)e, keyDirectObject, typeAEList, &list)) {
            if (!AECountItems(&list, &count) && count == 1)
                opened++;
            AEDisposeDesc(&list);
        }
    }
    update_title();
    return noErr;
}
int main(void) {
    MaxApplZone();
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();
    MenuHandle file = NewMenu(129, (Byte *)"\004File");
    AppendMenu(file, (Byte *)"\006Mark/M");
    AppendMenu(file, (Byte *)"\006Save/S");
    AppendMenu(file, (Byte *)"\012Save As\311/S");
    InsertMenu(file, 0);
    DrawMenuBar();
    Rect r = {150, 200, 360, 700};
    w = NewCWindow(NULL, &r, (Byte *)"\007Fixture", true, 4, (WindowPtr)-1, true, 0);
    if (!w)
        return 1;
    SetPort(w);
    update_title();
    AEEventHandlerUPP handler = NewAEEventHandlerUPP(event);
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, handler, 'oapp', false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, handler, 'odoc', false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, handler, 'quit', false);
    while (!stopped) {
        EventRecord ev;
        if (!WaitNextEvent(everyEvent, &ev, 5, NULL))
            continue;
        switch (ev.what) {
        case kHighLevelEvent:
            AEProcessAppleEvent(&ev);
            break;
        case updateEvt:
#ifdef SECURE_FIXTURE
            if (dialog && (WindowPtr)ev.message == (WindowPtr)dialog) {
                SetPort((WindowPtr)dialog);
                BeginUpdate((WindowPtr)dialog);
                DrawDialog(dialog);
                EndUpdate((WindowPtr)dialog);
                SetPort(w);
                break;
            }
#endif
            BeginUpdate(w);
            EraseRect(&w->portRect);
            MoveTo(24, 36);
            DrawString((Byte *)"\017Offline fixture");
            EndUpdate(w);
            break;
        case keyDown: {
            int c = ev.message & 255;
            if (ev.modifiers & cmdKey) {
#ifdef SECURE_FIXTURE
                if (c == 'd')
                    toggle_dialog();
#endif
                if (c == 'q')
                    stopped = true;
                if (c == 'm' && MenuKey(c) == ((129L << 16) | 1)) {
                    mark++;
                    HiliteMenu(0);
                }
            } else if (c == 13)
                enter++;
            else if (typed < 7 && c == "Hello 9"[typed])
                typed++;
            update_title();
            break;
        }
        case mouseDown:
            down_click = ev.where.h == 245 && ev.where.v == 222;
            down_drag = ev.where.h == 270 && ev.where.v == 240;
            break;
        case mouseUp: {
            if (down_click && ev.where.h == 245 && ev.where.v == 222)
                clicked++;
            if (down_drag && ev.where.h == 376 && ev.where.v == 280)
                dragged++;
            down_click = down_drag = false;
            update_title();
            break;
        }
        }
    }
#ifdef SECURE_FIXTURE
    if (dialog)
        DisposeDialog(dialog);
#endif
    DisposeWindow(w);
    return 0;
}
