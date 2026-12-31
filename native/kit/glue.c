/* Local replacement for the paired agent's binary network callbacks.
   Reuse the Toolbox operations unchanged, without opening a socket. */
#include "workspace.h"
#ifdef KIT_HTTPS
#include "extra.h"
#endif
#include <stdarg.h>
#include <ctype.h>

#ifdef CLASSIC_MCP
/* Use the PowerPC InterfaceLib routine instead of a low-memory load. */
#undef GetMBarHeight
extern pascal int16_t GetMBarHeight(void);
#endif

ToolWorkspace tool_work;
static struct {
    Output *out;
    size_t size;
    bool error, complete;
#ifndef CLASSIC_MCP
    bool image, started;
#endif
} response;

static void reset(Output *o) {
    response.size = 0;
    response.out = o;
    tool_work.data[0] = 0;
    response.error = response.complete = false;
#ifndef CLASSIC_MCP
    response.image = response.started = false;
#endif
}
void yield_tool(void) {
    pump(0);
}
bool send_frame(int status, const void *data, size_t n) {
    if (!kit_live())
        return false;
    if (status == kReady)
        return true;
#ifndef CLASSIC_MCP
    if (response.image && status != kError) {
        response.started = true;
        if (!png_packet(response.out, data, n, status == kOK)) {
            response.out->failed = true;
            png_reset();
            return false;
        }
        response.complete = status == kOK;
        return true;
    }
    if (response.started) {
        response.out->failed = true;
        return false;
    }
#endif
    if (n > KitBlock || status == kMore) {
        response.out->failed = true;
        return false;
    }
    if (n && data != tool_work.data)
        memcpy(tool_work.data, data, n);
    tool_work.data[n] = 0;
    response.size = n;
    response.complete = true;
    if (status == kError)
        response.error = true;
    return true;
}
void done(void) {
    send_frame(kOK, NULL, 0);
}
void reply_text(const char *s) {
    send_frame(kOK, s, strlen(s));
}
void fail(const char *s, int err) {
    char reason[240];
    if (err)
        snprintf(reason, sizeof reason, "%s (Mac OS error %d)", s, err);
    else
        snprintf(reason, sizeof reason, "%s", s);
    send_frame(kError, reason, strlen(reason));
}
bool append(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    size_t remaining = sizeof tool_work.data - response.size;
    int n = vsnprintf((char *)tool_work.data + response.size, remaining, fmt, args);
    va_end(args);
    if (n < 0 || (size_t)n >= remaining) {
        response.error = true;
        return false;
    }
    response.size += n;
    return true;
}
void finish_text(void) {
    if (response.error)
        fail("Tool output exceeded 32 KiB", 0);
    else
        send_frame(kOK, tool_work.data, response.size);
}
static bool finish(Output *o, bool ack) {
#ifndef CLASSIC_MCP
    if (response.started) {
        if (!response.complete)
            o->failed = true;
        png_reset();
        return !o->failed;
    }
#endif
    if (!response.complete) {
        error_result(o, "Incomplete Toolbox operation");
        return false;
    }
    if (response.error) {
        text_result(o, tool_work.data, response.size, true);
        return false;
    }
    if (ack)
        text_result(o, "OK", 2, false);
    else
        text_result(o, tool_work.data, response.size, false);
    return true;
}
static void add(Request *r, const void *p, size_t len) {
    int i = r->count++;
    r->arg[i] = (uint8_t *)p;
    r->len[i] = len;
}
static void arg(Request *r, const char *s) {
    add(r, s, strlen(s));
}
/* The original Toolbox ABI reads big-endian four byte values on PowerPC. */
static uint32_t numbers[kMaxArgs];
static void number(Request *r, uint32_t n) {
    int i = r->count;
    numbers[i] = n;
    add(r, &numbers[i], 4);
}
static void key(Request *r, const char *keyName, const char *mods) {
    int message, mask;
    if (!key_codes(keyName, mods, &message, &mask)) {
        fail("Invalid key or modifiers", 0);
        return;
    }
    r->op = "key";
    number(r, message);
    number(r, mask);
    dispatch(r);
}
/* Cursor Device Manager updates visible position asynchronously. Wait until
   the pointer is actually at the start before sending a button-down. Never
   repeat a button event. The existing timer handles the gesture and release. */
static void gesture(Call *c, Output *o) {
    bool drag = c->id == T_Drag;
    ProcessSerialNumber before, now;
    if (GetFrontProcess(&before)) {
        fail("No foreground application", 0);
        return;
    }
#ifdef CLASSIC_MCP
    if (c->id == T_ClickControl) {
        const char *problem = control_point(c, false);
        if (problem) {
            fail(problem, 0);
            return;
        }
    }
#endif
    uint32_t x = c->n[drag ? X1 : X], y = c->n[drag ? Y1 : Y];
    Rect bounds = (*GetMainDevice())->gdRect;
#ifdef CLASSIC_MCP
    /* A click-and-release on a menu title can enter sticky MenuSelect
       tracking. The foreground app then stops yielding to this server. */
    if ((c->id == T_Click || c->id == T_ClickControl) && (int)y < bounds.top + GetMBarHeight()) {
        fail("Menu bar clicks can block Mac OS. Use menu_select or key_press.", 0);
        return;
    }
#endif
    if (drag && (c->n[X2] >= (unsigned)bounds.right || c->n[Y2] >= (unsigned)bounds.bottom)) {
        fail("Invalid drag destination", 0);
        return;
    }
    Request r = {.op = "mouse"};
    number(&r, x);
    number(&r, y);
    number(&r, 0);
    dispatch(&r);
    if (response.error || !response.complete)
        return;
    Point p;
    uint32_t start = TickCount();
    do {
        pump(1);
        if (!kit_live())
            return;
        GetMouse(&p);
        LocalToGlobal(&p);
        if (p.h == (int)x && p.v == (int)y)
            break;
    } while ((uint32_t)(TickCount() - start) < 20);
    if (p.h != (int)x || p.v != (int)y || GetFrontProcess(&now) || memcmp(&before, &now, sizeof now)) {
        fail("Pointer or foreground changed before gesture", 0);
        return;
    }
    if (c->id == T_Move)
        return;
#ifdef CLASSIC_MCP
    if (c->id == T_ClickControl) {
        const char *problem = control_point(c, true);
        GetMouse(&p);
        LocalToGlobal(&p);
        if (problem || !kit_live() || GetFrontProcess(&now) || memcmp(&now, &before, sizeof now) ||
            p.h != (int)x || p.v != (int)y) {
            fail(problem ? problem : "Control or pointer changed before click", 0);
            return;
        }
    }
    if (c->id == T_ClickControl || modal_service)
        r.op = "control"; /* No additional move or yield before button down. */
#endif
    reset(o);
    numbers[2] = drag ? 1 : c->n[Clicks];
    if (drag) {
        number(&r, c->n[X2]);
        number(&r, c->n[Y2]);
    }
    dispatch(&r);
}

/* A foreground task can briefly miss the Time Manager sample while
   processing input. Retry only these read-only queries, never the shortcut
   or input that came before them. Stop if the foreground process changes. */
static void sample(Request *r, Output *o) {
    ProcessSerialNumber front, now;
    if (GetFrontProcess(&front)) {
        fail("No foreground process", 0);
        return;
    }
    for (int i = 0; i < 3; i++) {
        if (i) {
            pump(2);
            if (!kit_live() || GetFrontProcess(&now) || memcmp(&front, &now, sizeof now))
                return;
            reset(o);
        }
        dispatch(r);
        if (!response.error || strncmp((char *)tool_work.data, "Could not sample front app ", 27))
            return;
    }
}
static void menu_select(Call *c, Output *o) {
    ProcessSerialNumber front, after;
    if (GetFrontProcess(&front)) {
        fail("No front process", 0);
        return;
    }
    Request r = {.op = "menus"};
    arg(&r, c->s[Menu]);
    sample(&r, o);
    if (response.error || !response.complete)
        return;
    Str255 wanted;
    int n = strlen(c->s[Item]);
    wanted[0] = n;
    memcpy(wanted + 1, c->s[Item], n);
    int matches = 0;
    bool ambiguous = false;
    char shortcut[2] = {0};
    for (char *line = (char *)tool_work.data; *line;) {
        char *end = strchr(line, '\r');
        if (!end)
            break;
        char *tab = memchr(line, '\t', end - line);
        if (tab && tab - line <= 255 && end - tab >= 2) {
            Str255 title;
            title[0] = tab - line;
            memcpy(title + 1, line, title[0]);
            if (EqualString(wanted, title, false, true)) {
                matches++;
                ambiguous = end - tab > 2;
                shortcut[0] = tolower((unsigned char)tab[1]);
            }
        }
        line = end + 1;
    }
    reset(o);
    if (matches != 1 || shortcut[0] < 33 || GetFrontProcess(&after) ||
        memcmp(&front, &after, sizeof front)) {
        fail("No unique shortcut or foreground changed", 0);
        return;
    }
    if (ambiguous) {
        fail("This item may also need Shift, Option or Control. Use key_press with its exact keys", 0);
        return;
    }
    r.count = 0;
    key(&r, shortcut, "cmd");
}

bool save_stream(Call *c, Output *o, const ForkInfo *info) {
    Request r = {.op = c->id == T_WriteText ? "write" : "upload"};
    arg(&r, c->s[Path]);
    add(&r, info->kind, 4);
    add(&r, info->creator, 4);
    number(&r, info->data);
    number(&r, info->resources);
    number(&r, info->flags);
    number(&r, c->n[Overwrite]);
#ifdef CLASSIC_MCP
    if (c->edit_file)
        add(&r, c->edit_file, sizeof(HFileInfo));
#endif
    dispatch(&r);
    if (!response.complete || response.error) {
        finish(o, false);
        return false;
    }
    return true;
}
void run_tool(Call *c, Output *o) {
    if (!kit_live()) {
        o->failed = true;
        return;
    }
#ifdef CLASSIC_MCP
    /* Window inspection, Apple events, scripts and file operations
       need our normal process context. Never queue input for later. */
    if (modal_service) {
        bool safe = c->id == T_Ping || c->id == T_Key || c->id == T_Move ||
                    (c->id == T_Click && c->n[Clicks] == 1) ||
                    (c->id == T_Screen && !c->n[ScreenWindow]);
        if (!safe) {
            error_result(o, "Mac OS is busy. Use a screen region, mouse_move, a single click "
                            "or key_press. Other tools need the normal event loop.");
            return;
        }
    }
#endif
    reset(o);
    Request r = {0};
    char **s = c->s;
    uint32_t *n = c->n;
    bool ack = false;
    switch (c->id) {
#ifdef KIT_HTTPS
#ifdef CLASSIC_MCP
    case T_ClickControl:
        gesture(c, o);
        ack = true;
        break;
    case T_FrontState:
        front_state(c, o, tool_work.data);
        return;
    case T_DialogText:
        dialog_text(c, o, tool_work.data);
        return;
    case T_MenuState:
        menu_state(c, o);
        return;
    case T_WaitFile:
    case T_WaitProcess:
        wait_for_item(c, o);
        return;
    case T_Screen:
    case T_WaitScreen:
        capture_screen(c, o, tool_work.line);
        return;
    case T_Compare:
    case T_FileInfo:
    case T_AppInfo:
    case T_Resources:
    case T_Resource:
    case T_EditText:
        developer_tool(c, o, tool_work.data);
        return;
    case T_Extensions:
    case T_ControlPanels:
    case T_ScriptingAdditions:
    case T_Fonts:
        list_inventory(c, o, &tool_work.inventory);
        return;
    case T_ExecuteScript:
        execute_applescript(c, o);
        return;
    case T_Dictionary:
        script_dictionary(c, o);
        return;
    case T_Network:
        network_info(o);
        return;
    case T_WaitVolume:
        wait_for_volume(c, o);
        return;
#endif
    case T_WaitWindow:
    case T_WaitDialog:
    case T_Controls:
        inspect_window(c, o);
        return;
    case T_Search:
    case T_MoveFile:
    case T_RenameFile:
    case T_CopyFile:
        file_tool(c, o);
        return;
    case T_System:
        system_info(o);
        return;
#endif
#ifndef CLASSIC_MCP
    case T_Targets:
        r.op = "ping";
        dispatch(&r);
        if (!response.error && response.complete && response.size == 4 &&
            !memcmp(tool_work.data, "pong", 4))
            reply_text("local: pong");
        break;
#endif
    case T_Ping:
        r.op = "ping";
        break;
#ifdef CLASSIC_MCP
    case T_Status:
#else
    case T_Heartbeat:
    case T_AboutMac:
#endif
        r.op = "about";
        break;
#ifndef CLASSIC_MCP
    case T_Screen:
        r.op = "screen";
        response.image = true;
        number(&r, n[X]);
        number(&r, n[Y]);
        number(&r, n[Width]);
        number(&r, n[Height]);
        number(&r, n[Step]);
        break;
#endif
    case T_Processes:
        r.op = "processes";
        break;
    case T_Windows:
    case T_FrontWindow:
        r.op = "windows";
        number(&r, c->id == T_FrontWindow);
        break;
    case T_Menus:
    case T_MenuItems:
        r.op = "menus";
        if (c->id == T_MenuItems)
            arg(&r, s[Menu]);
        break;
    case T_MenuSelect:
        menu_select(c, o);
        ack = true;
        break;
    case T_Move:
    case T_Click:
    case T_Drag:
        gesture(c, o);
        ack = true;
        break;
    case T_Key:
        key(&r, s[KeyName], s[Modifiers]);
        ack = true;
        break;
    case T_TypeText:
        r.op = "type";
        arg(&r, s[Text]);
        ack = true;
        break;
    case T_GetClip:
    case T_SetClip:
        r.op = "clipboard";
        if (c->id == T_SetClip) {
            arg(&r, s[Text]);
            ack = true;
        }
        break;
    case T_Launch:
        r.op = "launch";
        arg(&r, s[Path] ? s[Path] : s[Creator]);
        number(&r, !s[Path]);
        ack = true;
        break;
    case T_Activate:
        r.op = "activate";
        arg(&r, s[Name]);
        ack = true;
        break;
    case T_QuitApp:
    case T_AppleEventTool:
        r.op = "event";
        arg(&r, c->id == T_QuitApp ? s[Name] : s[App]);
        arg(&r, c->id == T_QuitApp ? "quit" : s[Event]);
        ack = true;
        break;
    case T_OpenDocument:
        r.op = "open";
        arg(&r, s[App]);
        arg(&r, s[Path]);
        ack = true;
        break;
    case T_Volumes:
        r.op = "volumes";
        break;
    case T_Folder:
        r.op = "folder";
        arg(&r, s[Path]);
        number(&r, n[Offset]);
        break;
    case T_CreateFolder:
        r.op = "mkdir";
        arg(&r, s[Path]);
        ack = true;
        break;
    case T_ReadText:
        r.op = "read";
        arg(&r, s[Path]);
        number(&r, n[Offset]);
        number(&r, n[Length]);
        break;
    case T_Download:
    case T_Upload:
    case T_WriteText:
        transfer(c, o);
        return;
    default:
        error_result(o, "Unsupported native tool");
        return;
    }
    if (!response.complete && !o->failed && r.op) {
        if (c->id == T_Windows || c->id == T_FrontWindow || c->id == T_Menus || c->id == T_MenuItems)
            sample(&r, o);
        else
            dispatch(&r);
    }
    if (c->id == T_Folder && !response.error && !response.size)
        reply_text("(empty)");
#ifdef CLASSIC_MCP
    /* AESend uses kAENoReply. The target can cancel or defer its quit. */
    if (response.complete && !response.error && !o->failed &&
        (c->id == T_QuitApp || (c->id == T_AppleEventTool && !strcmp(s[Event], "quit")))) {
        reply_text("Quit request sent. Check list_processes for exit and wait_for_dialog for prompts.");
        ack = false;
    }
#endif
    finish(o, ack);
}
