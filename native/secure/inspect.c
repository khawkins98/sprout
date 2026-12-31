#include "extra.h"
#include <string.h>

/* Copy only the standard, visible Window Manager state while the sampled
   process is suspended. Never retain a foreign pointer across a yield or a
   TLS write. Do not invoke foreign control definitions or read edit fields. */
enum { MaxControls = 32, MaxWindows = 128, MaxItems = 128 };
typedef struct {
    Rect bounds;
    Str255 label;
    const char *kind;
    bool enabled, visible;
#ifdef CLASSIC_MCP
    int16_t value;
#endif
} ItemView;
static struct {
    Str255 owner, title;
#ifdef CLASSIC_MCP
    uintptr_t windowIdentity;
#endif
    Rect bounds;
    bool dialog, truncated;
    int count, omitted;
    ItemView items[MaxControls];
} view;

static bool matches(const char *want, ConstStringPtr actual) {
    if (!want)
        return true;
    Str255 s;
    s[0] = strlen(want);
    memcpy(s + 1, want, s[0]);
    return EqualString(s, actual, false, true);
}
static const char *kind(int n) {
    switch (n) {
    case btnCtrl:
        return "button";
    case chkCtrl:
        return "checkbox";
    case radCtrl:
        return "radio";
    default:
        return NULL;
    }
}
static void capture(ControlHandle h, WindowPtr w, Point origin, const char *type, bool enabled) {
    if (!h || !*h || GetHandleSize((Handle)h) < (int32_t)offsetof(ControlRecord, contrlTitle) + 1 ||
        (*h)->contrlOwner != w) {
        view.omitted++;
        return;
    }
    if (view.count >= MaxControls) {
        view.truncated = true;
        return;
    }
    ItemView *v = view.items + view.count++;
    v->bounds = (*h)->contrlRect;
    OffsetRect(&v->bounds, origin.h, origin.v);
    v->enabled = enabled && (*h)->contrlHilite != 255;
    v->visible = (*h)->contrlVis != 0;
    v->kind = type;
#ifdef CLASSIC_MCP
    if (type)
        v->value = (*h)->contrlValue;
#endif
    if (type) {
        size_t n = (*h)->contrlTitle[0] + 1;
        if ((size_t)GetHandleSize((Handle)h) >= offsetof(ControlRecord, contrlTitle) + n)
            memcpy(v->label, (*h)->contrlTitle, n);
    }
}
static void controls(WindowPeek window) {
    WindowPtr w = (WindowPtr)window;
    if (!window->contRgn || !*window->contRgn) {
        view.omitted++;
        return;
    }
    Rect rect = (**window->contRgn).rgnBBox;
    Point origin = {rect.top - window->port.portRect.top, rect.left - window->port.portRect.left};
    if (view.dialog) {
        int count = CountDITL((DialogPtr)w);
        if (count > MaxItems) {
            count = MaxItems;
            view.truncated = true;
        }
        for (int i = 1; i <= count; i++) {
            int16_t tag = 0;
            Handle control = NULL;
            GetDialogItem((DialogPtr)w, i, &tag, &control, &rect);
            const char *type = kind((tag & 127) - ctrlItem);
            if (type)
                capture((ControlHandle)control, w, origin, type, !(tag & itemDisable));
            else
                view.omitted++;
        }
    } else {
        ControlHandle h = window->controlList;
        for (int i = 0; h && i < MaxControls; i++) {
            if (!*h || GetHandleSize((Handle)h) < (int32_t)offsetof(ControlRecord, contrlTitle) + 1 ||
                (*h)->contrlOwner != w) {
                view.omitted++;
                return;
            }
            ControlHandle next = (*h)->nextControl;
            /* Only the standard button CDEF has these variant numbers.
               Unknown CDEFs contribute public geometry and flags only. */
            const char *type = NULL;
            Handle def = (*h)->contrlDefProc;
            if (def) {
                Str255 name;
                int16_t id = -1;
                ResType what = 0;
                GetResInfo(def, &id, &what, name);
                if (!ResError() && id == 0 && what == 'CDEF')
                    type = kind(GetControlVariant(h));
            }
            capture(h, w, origin, type, true);
            h = next;
        }
        if (h)
            view.truncated = true;
    }
}

#ifdef CLASSIC_MCP
/* Only statText is safe to copy. In particular, don't touch editable fields,
   hidden items, arbitrary user items or the application's drawing routines. */
static void copy_message(WindowPeek w, uint8_t *buffer, size_t *length, Handle *params) {
    int n = CountDITL((DialogPtr)w);
    Rect content = w->port.portRect;
    if (n > MaxItems) {
        view.truncated = true;
        n = MaxItems;
    }
    for (int i = 1; i <= n; ++i) {
        int16_t tag;
        Handle h = NULL;
        Rect bounds, visible;
        GetDialogItem((DialogPtr)w, i, &tag, &h, &bounds);
        if ((tag & 127) != statText || !h || !*h || !SectRect(&content, &bounds, &visible))
            continue;
        Size size = GetHandleSize(h);
        if (size <= 0)
            continue;
        if ((size_t)size + *length + 1 > KitBlock) {
            view.truncated = true;
            break;
        }
        if (*length)
            buffer[(*length)++] = '\r';
        for (Size j = 0; j < size; ++j) {
            unsigned char ch = (*h)[j];
            if (ch == '^' && j + 1 < size && (*h)[j+1] >= '0' && (*h)[j+1] <= '3') {
                Handle arg = params[(*h)[j+1] - '0'];
                if (arg && *arg) {
                    Size bytes = GetHandleSize(arg);
                    const unsigned char *s = (const unsigned char *)*arg;
                    if (bytes > 0 && s[0] + 1 <= bytes) {
                        if (*length + s[0] > KitBlock) {
                            view.truncated = true;
                            return;
                        }
                        memcpy(buffer + *length, s + 1, s[0]);
                        *length += s[0];
                        ++j;
                        continue;
                    }
                }
            }
            if (*length == KitBlock) {
                view.truncated = true;
                return;
            }
            buffer[(*length)++] = ch;
        }
    }
}
#endif
static bool snapshot(Call *c, uint8_t *message, size_t *length) {
#ifndef CLASSIC_MCP
    (void)message;
    (void)length;
#endif
    WindowPeek w;
    memset(&view, 0, sizeof view);
    Handle params[4] = {0};
    if (!foreground_windows(&w, view.owner, message ? params : NULL) || !matches(c->s[Owner], view.owner))
        return false;
    for (int i = 0; w && i < MaxWindows; i++, w = w->nextWindow) {
        if (!w->visible || !w->strucRgn || !*w->strucRgn)
            continue;
        Rect r = (**w->strucRgn).rgnBBox;
        if (r.right <= r.left || r.bottom <= r.top)
            continue;
        view.dialog = w->windowKind == dialogKind;
        if (c->id == T_WaitDialog && !view.dialog)
            continue;
        GetWTitle((WindowPtr)w, view.title);
        if (!matches(c->s[Title], view.title)) {
            if (c->id != T_WaitDialog && c->id != T_WaitWindow)
                return false;
            continue;
        }
        view.bounds = r;
#ifdef CLASSIC_MCP
        view.windowIdentity = (uintptr_t)w;
        if (message && view.dialog)
            copy_message(w, message, length, params);
        if (c->id == T_ClickControl || c->id == T_FrontState)
            controls(w);
#endif
        if (c->id == T_Controls)
            controls(w);
        return true;
    }
#ifdef CLASSIC_MCP
    if (c->id == T_FrontState && !c->s[Title] && !w)
        return true; /* Finder can own the menu bar with no open windows. */
#endif
    return false;
}
static void bounds(Output *out, Rect r) {
    print_json(out, "{\"left\":%d,\"top\":%d,\"right\":%d,\"bottom\":%d}", r.left, r.top, r.right,
               r.bottom);
}
static void control_list(Output *out) {
    puts_json(out, ",\"controls\":[");
    for (int i = 0; i < view.count && !out->failed; i++) {
        ItemView *v = view.items + i;
        if (i)
            puts_json(out, ",");
        puts_json(out, "{\"type\":");
        if (v->kind) {
            print_json(out, "\"%s\",\"label\":", v->kind);
            quote_mac(out, v->label + 1, v->label[0]);
        } else
            puts_json(out, "null,\"label\":null");
#ifdef CLASSIC_MCP
        if (v->kind && (!strcmp(v->kind, "checkbox") || !strcmp(v->kind, "radio")))
            print_json(out, ",\"value\":%d", v->value);
#endif
        print_json(out, ",\"visible\":%s,\"enabled\":%s,\"bounds\":", json_bool(v->visible),
                   json_bool(v->enabled));
        bounds(out, v->bounds);
        puts_json(out, "}");
    }
    print_json(
        out,
        "],\"truncated\":%s,\"omitted\":%d,\"limitations\":\"Standard buttons only. Custom drawing "
        "and edit text are not inspected. Unknown definitions have null type and label.\"",
        json_bool(view.truncated), view.omitted);
}
void inspect_window(Call *c, Output *out) {
    bool inspect = c->id == T_Controls;
    uint32_t start = TickCount(), limit = inspect ? 45 : (c->n[TimeoutMs] * 60 + 999) / 1000;
    bool found = false;
    for (;;) {
        if (!kit_live()) {
            out->failed = true;
            return;
        }
        found = snapshot(c, NULL, NULL);
        uint32_t elapsed = (uint32_t)(TickCount() - start);
        if (found || elapsed >= limit)
            break;
        uint32_t pause = limit - elapsed;
        pump(pause > 6 ? 6 : pause);
    }
    if (!kit_live()) {
        out->failed = true;
        return;
    }
    uint32_t ms = (uint32_t)(TickCount() - start) * 1000 / 60;
    if (!found) {
        const char *message = inspect ? "No matching front window" : "Window wait timed out";
#ifdef CLASSIC_MCP
        activity_tool_error(message, strlen(message));
#endif
        print_json(out,
                   "\"isError\":true,\"content\":[{\"type\":\"text\",\"text\":\"%s\"}],"
                   "\"structuredContent\":{\"matched\":false,\"timedOut\":%s,\"elapsedMs\":%lu}",
                   message, json_bool(!inspect), (unsigned long)ms);
        return;
    }
    print_json(
        out,
        "\"content\":[{\"type\":\"text\",\"text\":\"%s\"}],\"structuredContent\":{\"matched\":true,"
        "\"timedOut\":false,\"elapsedMs\":%lu,\"owner\":",
        inspect ? "Standard foreground controls" : "Window matched", (unsigned long)ms);
    quote_mac(out, view.owner + 1, view.owner[0]);
    puts_json(out, ",\"title\":");
    quote_mac(out, view.title + 1, view.title[0]);
    print_json(out, ",\"dialog\":%s,\"bounds\":", json_bool(view.dialog));
    bounds(out, view.bounds);
    if (inspect)
        control_list(out);
    puts_json(out, "}");
}

#ifdef CLASSIC_MCP
/* No window/control handles survive a yield. Recheck the entire selection
   after positioning the pointer and before dispatching a single click. */
const char *control_point(Call *c, bool verify) {
    static Rect earlier;
    static uintptr_t identity;
    static Str255 title;
    if (!snapshot(c, NULL, NULL))
        return "No matching front window";
    if (view.truncated)
        return "Incomplete control list. Inspect the front window first.";
    const ItemView *found = NULL;
    for (int i = 0; i < view.count; ++i) {
        const ItemView *v = &view.items[i];
        if (!v->visible || !v->kind || !matches(c->s[Label], v->label))
            continue;
        if (found)
            return "Multiple visible controls have that label";
        found = v;
    }
    if (!found)
        return "No visible standard control with that label";
    if (!found->enabled)
        return "Control is disabled";
    Rect r = found->bounds;
    Point p = {(r.top + r.bottom) / 2, (r.left + r.right) / 2};
    Rect screen = (*GetMainDevice())->gdRect;
    if (!PtInRect(p, &r) || !PtInRect(p, &view.bounds) || !PtInRect(p, &screen))
        return "Control is outside the visible window";
    if (verify) {
        if (identity != view.windowIdentity || !EqualRect(&earlier, &r) ||
            !EqualString(title, view.title, true, true))
            return "Control or window changed before click";
    } else {
        identity = view.windowIdentity;
        earlier = r;
        memcpy(title, view.title, 1 + view.title[0]);
        c->n[X] = p.h;
        c->n[Y] = p.v;
    }
    return NULL;
}

/* One foreground sample. Copy both the dialog and the menu titles into
   the shared transfer scratch before the first write can yield to another app. */
void front_state(Call *c, Output *out, uint8_t *buffer) {
    size_t length = 0;
    if (!snapshot(c, buffer, &length)) {
        error_result(out, "Cannot sample matching foreground application and window");
        return;
    }
    size_t menus = sampled_menus(buffer + length, KitBlock - length, &view.truncated);
    puts_json(out, "\"content\":[{\"type\":\"text\",\"text\":\"");
    escape_mac(out, view.owner + 1, view.owner[0]);
    if (view.title[0]) {
        puts_json(out, " | ");
        escape_mac(out, view.title + 1, view.title[0]);
    }
    if (length) {
        puts_json(out, "\\n");
        escape_mac(out, buffer, length);
    }
    puts_json(out, "\"}],\"structuredContent\":{\"owner\":");
    quote_mac(out, view.owner + 1, view.owner[0]);
    puts_json(out, ",\"title\":");
    if (view.windowIdentity)
        quote_mac(out, view.title + 1, view.title[0]);
    else
        puts_json(out, "null");
    puts_json(out, ",\"bounds\":");
    if (view.windowIdentity)
        bounds(out, view.bounds);
    else
        puts_json(out, "null");
    print_json(out, ",\"dialog\":%s,\"text\":", json_bool(view.dialog));
    quote_mac(out, buffer, length);
    puts_json(out, ",\"menus\":[");
    for (size_t i = 0; i < menus; ) {
        const uint8_t *name = buffer + length + i;
        if (i)
            puts_json(out, ",");
        quote_mac(out, name + 1, *name);
        i += 1 + *name;
    }
    puts_json(out, "]");
    control_list(out);
    puts_json(out, "}");
    memset(buffer, 0, length + menus);
}

void dialog_text(Call *c, Output *out, uint8_t *buffer) {
    size_t length = 0;
    if (!snapshot(c, buffer, &length) || !view.dialog) {
        error_result(out, "No matching front standard dialog");
        return;
    }
    const char *empty = "No accessible static message. Edit fields and custom drawing are omitted.";
    puts_json(out, "\"content\":[{\"type\":\"text\",\"text\":");
    if (length)
        quote_mac(out, buffer, length);
    else
        quote_mac(out, empty, strlen(empty));
    puts_json(out, "}],\"structuredContent\":{\"owner\":");
    quote_mac(out, view.owner + 1, view.owner[0]);
    puts_json(out, ",\"title\":");
    quote_mac(out, view.title + 1, view.title[0]);
    puts_json(out, ",\"text\":");
    quote_mac(out, buffer, length);
    print_json(out, ",\"truncated\":%s}", json_bool(view.truncated));
    memset(buffer, 0, length);
}

bool screen_window(Call *c, int *x, int *y, int *width, int *height) {
    Rect r, screen = (*GetMainDevice())->gdRect;
    if (!snapshot(c, NULL, NULL) || !SectRect(&screen, &view.bounds, &r))
        return false;
    *x = r.left - screen.left;
    *y = r.top - screen.top;
    *width = r.right - r.left;
    *height = r.bottom - r.top;
    return true;
}
#endif
