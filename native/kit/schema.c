#include "kit.h"
#include "yyjson.h"
#include <stdio.h>
#include <string.h>

#define READ true, false
#define CHANGE false, true
#define ACTION false, false
const Tool tools[ToolCount] = {
    [T_Ping] = {"ping", "Check the local app.", READ, {0}},
#ifdef CLASSIC_MCP
    /* Pre-0.4.9 journal IDs still need display names, but no call schemas. */
    [T_Targets] = {.name = "list_targets"},
    [T_Heartbeat] = {.name = "heartbeat"},
    [T_AboutMac] = {.name = "get_about"},
#else
    [T_Targets] = {"list_targets", "List this server's single local target.", READ, {0}},
    [T_Heartbeat] = {"heartbeat",
                     "Read foreground app, memory, uptime, display and pointer.",
                     READ,
                     {0}},
    [T_AboutMac] = {"get_about", "Read system version, machine ID, RAM and display mode.", READ, {0}},
#endif
#ifdef CLASSIC_MCP
    [T_Screen] = {"screenshot", "PNG of main screen, region, or window=true for the visible front window. "
                  "Use max_width for a bounded preview or step 2 or 4. detailed adds signature, bounds, time and PNG bytes. "
                  "Pass the same signature as since to skip unchanged images.",
                  READ, {-X,-Y,-Width,-Height,-Step,-ScreenWindow,-Owner,-Title,-ScreenMode,-ScreenToken,-Detailed,-MaxWidth}},
#else
    [T_Screen] =
        {"screenshot",
         "Capture main display PNG. Zero dimensions extend to the edge. Use step 2 or 4 for previews.",
         READ,
         {-X, -Y, -Width, -Height, -Step}},
#endif
    [T_Processes] = {"list_processes", "List running apps with signatures and memory.", READ, {0}},
    [T_Windows] = {"list_windows",
                   "List the foreground application's visible windows and bounds.",
                   READ,
                   {0}},
    [T_FrontWindow] = {"get_front_window",
                       "Read the foreground app and first visible window.",
                       READ,
                       {0}},
    [T_Menus] = {"list_menus", "Read foreground menu titles.", READ, {0}},
    [T_MenuItems] = {"get_menu_items",
                     "Read menu items and Command shortcuts. Uncertain modifiers are marked ambiguous.",
                     READ,
                     {Menu}},
    [T_MenuSelect] = {"menu_select",
                      "Invoke a unique menu item with its Command shortcut. Declines an ambiguous key.",
                      CHANGE,
                      {Menu, Item}},
    [T_Move] = {"mouse_move", "Move to full resolution screen coordinates.", ACTION, {X, Y}},
#ifdef CLASSIC_MCP
    [T_Click] = {"click", "Click below the menu bar. For menu commands use menu_select or key_press.",
                 CHANGE, {X, Y, -Clicks}},
#else
    [T_Click] = {"click", "Click at full resolution coordinates.", CHANGE, {X, Y, -Clicks}},
#endif
    [T_Drag] = {"mouse_drag",
                "Drag between two full resolution screen points.",
                CHANGE,
                {X1, Y1, X2, Y2}},
    [T_Key] = {"key_press",
               "Send a US key. Comma-separated cmd, shift, opt or ctrl modifiers.",
               CHANGE,
               {KeyName, -Modifiers}},
    [T_TypeText] = {"type_text", "Type Mac Roman text into the foreground app.", CHANGE, {Text}},
    [T_GetClip] = {"get_clipboard", "Read up to 32 KiB of TEXT scrap.", READ, {0}},
    [T_SetClip] = {"set_clipboard", "Replace TEXT scrap with Mac Roman text.", CHANGE, {Text}},
    [T_Launch] = {"launch_app",
                  "Launch by full HFS path or four-character creator. Supply exactly one.",
                  ACTION,
                  {-Path, -Creator}},
    [T_Activate] = {"activate_app", "Activate a running app by name or creator.", ACTION, {Name}},
    [T_QuitApp] = {"quit_app", "Request a normal quit. Save dialogs may remain.", CHANGE, {Name}},
    [T_AppleEventTool] = {"send_appleevent",
                          "Send open application or quit to a running app.",
                          CHANGE,
                          {App, Event}},
    [T_OpenDocument] = {"open_document",
                        "Send an open-document event to Finder or a running app.",
                        ACTION,
                        {Path, -App}},
    [T_Volumes] = {"get_volumes", "List mounted volumes and free space.", READ, {0}},
    [T_Folder] = {"list_folder",
                  "List up to 128 entries with type, creator and fork lengths.",
                  READ,
                  {Path, -Offset}},
    [T_CreateFolder] = {"create_folder", "Create a folder under an existing parent.", ACTION, {Path}},
    [T_ReadText] = {"read_text",
                    "Read a Mac Roman byte range with LF newlines.",
                    READ,
                    {Path, -Offset, -Length}},
    [T_WriteText] = {"write_text",
                     "Write Mac Roman with CR newlines and preserve resources on replacement.",
                     CHANGE,
                     {Path, Text, -Creator, -Overwrite}},
    [T_Upload] = {"upload_file",
                  "Send base64 data to an HFS file, in order, up to 32768 decoded bytes per call. Set "
                  "total for multiple calls. Filename is a label.",
                  CHANGE,
                  {Filename, Path, Data, -MacBinary, -FileType, -Creator, -Overwrite, -Offset, -Total}},
    [T_Download] = {"download_file",
                    "Read one byte range into structuredContent.data as base64. Continue at "
                    "nextOffset. Filename is a label.",
                    READ,
                    {Path, Filename, -MacBinary, -Offset, -Length}},
#ifdef KIT_HTTPS
    [T_WaitWindow] = {"wait_for_window",
                      "Wait up to timeout_ms for a visible foreground-app window. Optional exact title "
                      "and owner. Zero polls once.",
                      READ,
                      {-Title, -Owner, -TimeoutMs}},
    [T_WaitDialog] = {"wait_for_dialog",
                      "Wait for a visible standard Dialog Manager dialog. Optional exact title and "
                      "foreground owner.",
                      READ,
                      {-Title, -Owner, -TimeoutMs}},
    [T_Controls] = {"get_window_controls",
                    "Inspect standard controls on the first visible foreground window. Optional owner "
                    "and title guards. Custom content is omitted.",
                    READ,
                    {-Owner, -Title}},
    [T_Search] =
        {"search_files",
         "Search an explicit HFS folder for files by name or * and ? pattern, extension (no dot), "
         "file_type or creator. Combine filters. max_depth defaults to 0. Up to 512 catalog entries.",
         READ,
         {Path, -Name, -NamePattern, -Extension, -FileType, -Creator, -Depth, -Limit}},
    [T_MoveFile] = {"move_file",
                    "Move a file into another folder on this volume. Supply full source and "
                    "destination paths with the same leaf. Never replaces.",
                    CHANGE,
                    {SourcePath, DestPath}},
    [T_RenameFile] = {"rename_file",
                      "Rename a file within its current folder. Supply full source path and a single "
                      "new_name. Never replaces.",
                      CHANGE,
                      {SourcePath, LeafName}},
    [T_CopyFile] = {"copy_file",
                    "Copy both forks and Finder information to an absent destination. Supply two full "
                    "HFS file paths.",
                    ACTION,
                    {SourcePath, DestPath}},
    [T_System] = {"get_system_info",
                  "Read reported CPU, clock, Mac OS, memory, disk space and display configuration.",
                  READ,
                  {0}},
#ifdef CLASSIC_MCP
    [T_WaitVolume] = {"wait_for_volume",
                      "Wait for a volume to be mounted (default) or unmounted. Supply name (optional colon) "
                      "or previous_names from get_volumes before the action to detect a change. "
                      "Read-only. Already true returns immediately. Zero timeout samples once.",
                      READ,
                      {-Name, -PreviousNames, -VolumeState, -TimeoutMs}},
    [T_Network] = {"get_network_info",
                   "Read this Mac's IPv4 address, subnet mask, gateway, primary DNS, MAC address, "
                   "MTU and DHCP status. dnsServers holds only the primary address. dhcpDnsServers "
                   "lists addresses offered by DHCP. Missing values are null. No network probes.",
                   READ,
                   {0}},
    [T_ExecuteScript] = {"execute_applescript",
                         "Run trusted AppleScript on the Mac with the user's privileges. Source is "
                         "logged. Returns display text or a compile/runtime error. Cooperative timeout "
                         "does not undo actions. Never retry automatically.",
                         CHANGE,
                         {ScriptSource, -TimeoutMs}},
    [T_Dictionary] = {"get_script_dictionary",
                      "Read AppleScript commands and object classes without launching the app. "
                      "Supply an installed application path (HFS) or a running app name. "
                      "Page through entries with nextOffset.",
                      READ,
                      {-Path, -App, -Offset, -Limit}},
#define INVENTORY(subject) subject " Optional name is exact, ignoring case. Set detailed for metadata. " \
                            "Continue with nextOffset.", READ, {-Name, -Detailed, -Offset, -Limit}
    [T_Extensions] = {"list_extensions", INVENTORY("List enabled and disabled Extensions folder files.")},
    [T_ControlPanels] = {"list_control_panels", INVENTORY("List enabled and disabled Control Panels files.")},
    [T_ScriptingAdditions] = {"list_scripting_additions", INVENTORY("List installed Scripting Additions files.")},
    [T_Fonts] = {"list_fonts", INVENTORY("List registered font families. Details include a representative font file.")},
#undef INVENTORY
    [T_ClickControl] = {"click_control", "Click one visible, enabled standard button, checkbox or radio by "
                        "exact label. Optional front owner and title guards. Verify the outcome before retrying.",
                        CHANGE, {Label, -Owner, -Title}},
    [T_DialogText] = {"get_dialog_text", "Read static message text from the front standard dialog. "
                      "Edit fields and custom drawing are omitted.", READ, {-Owner, -Title}},
    [T_WaitProcess] = {"wait_for_process", "Wait for an exact process name to be running or exited. "
                       "Zero timeout samples once.", READ, {Name, -ProcessState, -TimeoutMs}},
    [T_WaitFile] = {"wait_for_file", "Wait for a full HFS file path to exist, disappear or stay stable "
                    "in identity, modification time and both fork sizes. Missing parent folders count "
                    "as absent. Zero timeout samples once.",
                    READ, {Path, -FileState, -StableMs, -TimeoutMs}},
    [T_WaitScreen] = {"wait_for_screen_change", "Wait for sampled pixels to change. Supply a screenshot "
                      "signature as since with the same region and step, or start a new baseline. "
                      "Returns a signature without image data.",
                      READ, {-X, -Y, -Width, -Height, -Step, -ScreenWindow, -Owner, -Title, -ScreenToken, -TimeoutMs, -MaxWidth}},
    [T_MenuState] = {"get_menu_state", "Inspect the current enabled state, checkmark and shortcut of one "
                     "exact item on a foreground menu. Optional owner guard.", READ, {Menu, Item, -Owner}},
    [T_FileInfo] = {"get_file_info", "Inspect an HFS file's Finder metadata, dates and both fork sizes.", READ, {Path}},
    [T_Resources] = {"list_resources", "Page through a file's resource map without loading its resources. "
                     "Optionally filter by four-character resource_type.", READ, {Path, -ResourceType, -Offset, -Limit}},
    [T_Resource] = {"get_resource", "Read a resource by four-character resource_type and signed ID. "
                    "Returns raw on-disk bytes as base64. Continue with nextOffset.", READ,
                    {Path, ResourceType, ResourceID, -Offset, -Length}},
    [T_AppInfo] = {"get_application_info", "Inspect an APPL file's version, creator, code architecture "
                   "and SIZE memory settings without launching it.", READ, {Path}},
    [T_EditText] = {"edit_text", "Replace exactly one literal old_text in a Mac Roman TEXT file up to "
                    "32 KiB. Preserve the resource fork. Missing or ambiguous matches fail.", CHANGE,
                    {Path, OldText, NewText}},
    [T_Status] = {"get_status", "Read Mac OS version, foreground app, memory, uptime, display and pointer.",
                  READ, {0}},
    [T_FrontState] = {"get_front_state", "One foreground sample: app, window, dialog message, standard "
                      "controls and menu titles. Optional owner/title guards. No editable text.", READ, {-Owner, -Title}},
    [T_Compare] = {"compare_files", "Compare data and resource forks byte for byte at two HFS paths. "
                   "Reports each fork separately.", READ, {SourcePath, DestPath}},
#endif
#endif
};
static const char *names[FieldCount] = {
    "",           "x",         "y",         "width",     "height", "step",   "menu",        "item",
    "clicks",     "x1",        "y1",        "x2",        "y2",     "key",    "modifiers",   "text",
    "path",       "creator",   "name",      "app",       "event",  "offset", "length",      "overwrite",
    "filename",   "macbinary", "file_type", "data",      "total",  "target", "owner",       "title",
    "timeout_ms", "pattern",   "extension", "max_depth", "limit",  "source", "destination", "new_name",
#ifdef CLASSIC_MCP
    "state", "previous_names", "source", "detailed",
    "label", "state", "state", "stable_ms", "window", "color", "since",
    "resource_type", "id", "old_text", "new_text", "max_width",
#endif
};
#define STR "\"type\":\"string\""
#define INT "\"type\":\"integer\""
#define BOOL "\"type\":\"boolean\""
static const char *schema(enum ToolID t, int f) {
    switch (f) {
#ifdef CLASSIC_MCP
#define VOLUME_NAME STR ",\"minLength\":1,\"maxLength\":32,\"pattern\":\"^[^:\\\\x00-\\\\x1f\\\\x7f]{1,31}:?$\""
    case ProcessState:
        return STR ",\"enum\":[\"running\",\"exited\"],\"default\":\"running\"";
    case FileState:
        return STR ",\"enum\":[\"exists\",\"absent\",\"stable\"],\"default\":\"exists\"";
    case MaxWidth:
        return INT ",\"minimum\":1,\"maximum\":4096";
    case StableMs:
        return INT ",\"minimum\":100,\"maximum\":10000,\"default\":500";
    case ResourceID:
        return INT ",\"minimum\":-32768,\"maximum\":32767";
    case ResourceType:
        return STR ",\"minLength\":4,\"maxLength\":4";
    case OldText:
        return STR ",\"minLength\":1,\"maxLength\":32768";
    case NewText:
        return STR ",\"maxLength\":32768";
    case ScreenMode:
        return STR ",\"enum\":[\"rgb\",\"mono\",\"indexed\"],\"default\":\"rgb\"";
    case ScreenToken:
        return STR ",\"pattern\":\"^[0-9a-f]{8}$\"";
    case ScreenWindow:
    case Detailed:
        return BOOL ",\"default\":false";
    case Name:
        if (inventory_tool(t) && t != T_Fonts)
            return STR ",\"minLength\":1,\"maxLength\":31,\"pattern\":\"^[^:\\\\x00-\\\\x1f\\\\x7f]+$\"";
        return t == T_WaitVolume ? VOLUME_NAME : STR ",\"minLength\":1,\"maxLength\":255";
    case ScriptSource:
        return STR ",\"minLength\":1,\"maxLength\":8192";
    case PreviousNames:
        return "\"type\":\"array\",\"minItems\":1,\"maxItems\":128,\"items\":{" VOLUME_NAME "}";
    case VolumeState:
        return STR ",\"enum\":[\"mounted\",\"unmounted\"],\"default\":\"mounted\"";
#undef VOLUME_NAME
#endif
    case Text:
        return t == T_TypeText ? STR ",\"maxLength\":2048" : STR ",\"maxLength\":32768";
    case TimeoutMs:
#ifdef CLASSIC_MCP
        if (t == T_ExecuteScript)
            return INT ",\"minimum\":100,\"maximum\":10000,\"default\":3000";
        if (t == T_WaitVolume)
            return INT ",\"minimum\":0,\"maximum\":10000,\"default\":10000";
#endif
        return INT ",\"minimum\":0,\"maximum\":10000,\"default\":3000";
    case Limit:
#ifdef CLASSIC_MCP
        if (inventory_tool(t) || t == T_Resources)
            return INT ",\"minimum\":1,\"maximum\":32,\"default\":32";
#endif
        return INT ",\"minimum\":1,\"maximum\":64,\"default\":32";
    case Depth:
        return INT ",\"minimum\":0,\"maximum\":4,\"default\":0";
    case LeafName:
    case Extension:
        return STR ",\"minLength\":1,\"maxLength\":31";
    case Step:
        return INT ",\"enum\":[1,2,4],\"default\":1";
    case Clicks:
        return INT ",\"enum\":[1,2,3],\"default\":1";
    case Offset:
        return t == T_Folder ? INT ",\"minimum\":0,\"maximum\":32766,\"default\":0"
                             : INT ",\"minimum\":0,\"maximum\":2147483647,\"default\":0";
    case Length:
        return INT ",\"minimum\":1,\"maximum\":32768,\"default\":16384";
    case Total:
        return INT ",\"minimum\":0,\"maximum\":134218110";
    case Overwrite:
        return BOOL ",\"default\":false";
    case MacBinary:
        return BOOL ",\"default\":true";
    case FileType:
    case Creator:
        return STR ",\"minLength\":4,\"maxLength\":4";
    case Event:
        return STR ",\"enum\":[\"oapp\",\"quit\"]";
    case Data:
        return STR ",\"contentEncoding\":\"base64\",\"maxLength\":43692";
#ifndef CLASSIC_MCP
    case Target:
        return "\"type\":[\"string\",\"null\"],\"enum\":[\"local\",null]";
#endif
    case Modifiers:
        return STR ",\"maxLength\":63";
    default:
        if ((f >= X && f <= Height) || (f >= X1 && f <= Y2))
            return INT ",\"minimum\":0,\"maximum\":32767";
        return STR ",\"minLength\":1,\"maxLength\":255";
    }
}
static int field_at(int t, int i) {
    int n = tools[t].fields[i];
    return n < 0 ? -n : n;
}
/* Keep retired names at their original journal IDs for existing logs.
   Discovery and method resolution must always agree. */
static bool published(int id) {
#ifdef CLASSIC_MCP
    return id != T_Targets && id != T_Heartbeat && id != T_AboutMac;
#else
    (void)id;
    return true;
#endif
}
enum ToolID tool_id(yyjson_val *name) {
    for (int i = 0; i < ToolCount; i++)
        if (published(i) && yyjson_equals_str(name, tools[i].name))
            return (enum ToolID)i;
    return ToolCount;
}
static void catalog(Output *o) {
    puts_json(o, "\"tools\":[");
    unsigned listed = 0;
    for (int t = 0; t < ToolCount; t++) {
        if (!published(t))
            continue;
        const Tool *tool = tools + t;
        print_json(o, "%s{\"name\":\"%s\",\"description\":", listed++ ? "," : "", tool->name);
        quote_mac(o, tool->description, strlen(tool->description));
        print_json(
            o,
            ",\"annotations\":{\"readOnlyHint\":%s,\"destructiveHint\":%s,\"openWorldHint\":true},"
            "\"inputSchema\":{\"type\":\"object\",\"additionalProperties\":false,\"properties\":{",
            tool->read ? "true" : "false", tool->destructive ? "true" : "false");
        int n = 0;
        for (; tool->fields[n]; n++) {
            int f = field_at(t, n);
            print_json(o, "%s\"%s\":{%s}", n ? "," : "", names[f], schema(t, f));
        }
#ifndef CLASSIC_MCP
        if (t != T_Targets)
            print_json(o, "%s\"target\":{%s}", n ? "," : "", schema(t, Target));
#endif
        puts_json(o, "},\"required\":[");
        bool first = true;
        for (int i = 0; tool->fields[i]; i++)
            if (tool->fields[i] > 0) {
                print_json(o, "%s\"%s\"", first ? "" : ",", names[tool->fields[i]]);
                first = false;
            }
        puts_json(o, "]");
#ifdef CLASSIC_MCP
        if (t == T_Dictionary)
            puts_json(o, ",\"oneOf\":[{\"required\":[\"path\"]},{\"required\":[\"app\"]}]");
        if (t == T_WaitVolume)
            puts_json(o, ",\"oneOf\":[{\"required\":[\"name\"]},{\"required\":[\"previous_names\"]}]");
#endif
        if (t == T_Launch)
            puts_json(o, ",\"oneOf\":[{\"required\":[\"path\"]},{\"required\":[\"creator\"]}]");
#ifdef KIT_HTTPS
        if (t == T_Search)
            puts_json(o, ",\"anyOf\":[{\"required\":[\"name\"]},{\"required\":[\"pattern\"]},{"
                         "\"required\":[\"extension\"]},{\"required\":[\"file_type\"]},{\"required\":["
                         "\"creator\"]}],\"not\":{\"required\":[\"name\",\"pattern\"]}");
#endif
        puts_json(o, "}}");
    }
    puts_json(o, "]");
}

static int compare_ascii(const char *p, const char *lower, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char ch = p[i];
        if (ch >= 'A' && ch <= 'Z')
            ch += 32;
        if (ch != (unsigned char)lower[i])
            return 1;
    }
    return 0;
}
bool private_leaf(const char *p, size_t n) {
    return (n == 8 && !compare_ascii(p, "run keys", n)) ||
           (n == 11 && !compare_ascii(p, "classic key", n)) ||
           (n == 12 && !compare_ascii(p, "mcp identity", n)) ||
           (n >= 8 && !compare_ascii(p, "mcp tls ", 8)) ||
           (n == 8 && !compare_ascii(p, "host.key", n)) ||
           (n == 16 && !compare_ascii(p, "pairing code.txt", n));
}
static bool path_ok(char *s, enum ToolID id) {
    if (!strchr(s, ':') || *s == ':' || strstr(s, "::"))
        return false;
    size_t size = strlen(s);
    if (s[size - 1] == ':') {
        if (id == T_CreateFolder)
            s[size - 1] = 0;
        else if (id != T_Folder
#ifdef KIT_HTTPS
                 && id != T_Search
#endif
        )
            return false;
    }
    if (!strchr(s, ':'))
        return false;
    for (char *p = s; *p;) {
        size_t n = strcspn(p, ":");
        if (!n || n > 31)
            return false;
        for (size_t i = 0; i < n; i++)
            if ((uint8_t)p[i] < 32)
                return false;
        if (private_leaf(p, n))
            return false;
        p += n;
        if (*p)
            p++;
    }
    return true;
}
#ifdef CLASSIC_MCP
/* Normalize inside the private request arena, after the journal saved the original JSON. */
static bool volume_name(yyjson_val *v) {
    char *s = (char *)yyjson_get_str(v);
    if (!s || !to_mac(s, yyjson_get_len(v)))
        return false;
    size_t len = strlen(s);
    if (len && s[len - 1] == ':')
        s[--len] = 0;
    if (!len || len > 31)
        return false;
    for (; *s; ++s)
        if ((uint8_t)*s < 32 || *s == 127 || *s == ':')
            return false;
    return true;
}
#endif
static bool value(Call *c, int f, yyjson_val *v) {
#ifdef CLASSIC_MCP
    if (f == MaxWidth) {
        if (!yyjson_is_uint(v) || !yyjson_get_uint(v) || yyjson_get_uint(v) > 4096)
            return false;
        c->n[f] = (uint32_t)yyjson_get_uint(v);
        return true;
    }
    if (f == StableMs || f == ResourceID) {
        /* A uint64 outside the signed range must never wrap to a valid negative ID. */
        if (!yyjson_is_int(v) || (yyjson_is_uint(v) && yyjson_get_uint(v) > INT64_MAX))
            return false;
        int64_t number = yyjson_get_sint(v);
        if (number < (f == StableMs ? 100 : -32768) || number > (f == StableMs ? 10000 : 32767))
            return false;
        c->n[f] = (uint32_t)number;
        return true;
    }
    if (f == ProcessState || f == FileState || f == ScreenMode) {
        const char *const states[][3] = {{"running","exited",NULL},{"exists","absent","stable"},
                                         {"rgb","mono","indexed"}};
        int k = f == ProcessState ? 0 : f == FileState ? 1 : 2;
        for (int i = 0; i < 3 && states[k][i]; ++i)
            if (yyjson_equals_str(v, states[k][i])) {
                c->n[f] = i;
                return true;
            }
        return false;
    }
    if (f == Detailed || f == ScreenWindow) {
        if (!yyjson_is_bool(v))
            return false;
        c->n[f] = yyjson_get_bool(v);
        return true;
    }
    if (f == PreviousNames) {
        if (!yyjson_arr_size(v) || yyjson_arr_size(v) > MaxVolumes)
            return false;
        size_t i, count;
        yyjson_val *name;
        yyjson_arr_foreach(v, i, count, name)
            if (!volume_name(name))
                return false;
        c->previous = v;
        return true;
    }
    if (c->id == T_WaitVolume && f == Name) {
        c->s[Name] = (char *)yyjson_get_str(v);
        return volume_name(v);
    }
    if (f == VolumeState) {
        c->n[f] = yyjson_equals_str(v, "unmounted");
        return c->n[f] || yyjson_equals_str(v, "mounted");
    }
#endif
    if (f == TimeoutMs || f == Depth || f == Limit) {
        if (!yyjson_is_uint(v) || yyjson_get_uint(v) > (f == TimeoutMs ? 10000u
                                                        : f == Depth   ? 4u
                                                                       : 64u))
            return false;
        c->n[f] = (uint32_t)yyjson_get_uint(v);
        return f != Limit || c->n[f] > 0;
    }
    if (f == Overwrite || f == MacBinary) {
        if (!yyjson_is_bool(v))
            return false;
        c->n[f] = yyjson_get_bool(v);
        return true;
    }
    if ((f >= X && f <= Step) || (f >= Clicks && f <= Y2) || f == Length || f == Offset || f == Total) {
        if (!yyjson_is_uint(v) || yyjson_get_uint(v) > 0x7fffffffu)
            return false;
        uint32_t n = c->n[f] = (uint32_t)yyjson_get_uint(v);
        switch (f) {
        case Step:
            return n == 1 || n == 2 || n == 4;
        case Clicks:
            return n >= 1 && n <= 3;
        case Length:
            return n >= 1 && n <= KitBlock;
        case Offset:
            return c->id != T_Folder || n < 32767;
        case Total:
            return n <= KitMaxFile + 382;
        default:
            return n <= 32767;
        }
    }
#ifndef CLASSIC_MCP
    if (f == Target)
        return yyjson_is_null(v) || yyjson_equals_str(v, "local");
#endif
    if (!yyjson_is_str(v))
        return false;
    char *s = c->s[f] = (char *)yyjson_get_str(v);
    size_t n = yyjson_get_len(v);
    if (strlen(s) != n)
        return false;
    if (f == Data)
        return n <= 43692;
    if (!to_mac(s, n))
        return false;
    n = strlen(s);
#ifdef CLASSIC_MCP
    if (f == ScreenToken)
        return n == 8 && strspn(s, "0123456789abcdef") == n;
    if (f == ResourceType)
        return n == 4;
    if (f == OldText || f == NewText)
        return n <= KitBlock && (f == NewText || n);
    if (f == Name && inventory_tool(c->id)) {
        if (!n || n > (c->id == T_Fonts ? 255u : 31u))
            return false;
        for (size_t i = 0; i < n; ++i)
            if ((uint8_t)s[i] < 32 || s[i] == 127 || (s[i] == ':' && c->id != T_Fonts))
                return false;
        return true;
    }
    if (f == ScriptSource)
        return n && n <= 8192 && s[strspn(s, " \t\r")];
#endif
    if (f == Text)
        return n <= (c->id == T_TypeText ? 2048 : KitBlock);
    if (f == Modifiers)
        return n <= 63;
    if (!n || n > 255)
        return false;
    if (f == Path || f == SourcePath || f == DestPath)
        return path_ok(s, c->id);
    if (f == LeafName || f == Extension) {
        if (n > 31 || strpbrk(s, ":/") || *s == '.')
            return false;
        char full[40];
        snprintf(full, sizeof full, "Disk:%s", s);
        return path_ok(full, c->id);
    }
    if (f == FileType || f == Creator)
        return n == 4;
    if (f == Event)
        return !strcmp(s, "oapp") || !strcmp(s, "quit");
    if (f == Filename) {
        if (*s == '.' || strpbrk(s, "/:\\\\"))
            return false;
        for (; *s; s++)
            if ((uint8_t)*s < 32)
                return false;
    }
    return true;
}
static bool object(yyjson_val *o) {
    if (!yyjson_is_obj(o) || yyjson_obj_size(o) > 16)
        return false;
    size_t i, max;
    yyjson_val *key, *v;
    yyjson_obj_foreach(o, i, max, key, v) {
        const char *s = yyjson_get_str(key);
        if (strlen(s) != yyjson_get_len(key) || yyjson_obj_get(o, s) != v)
            return false;
    }
    return true;
}
static bool arguments(Call *c, yyjson_val *args) {
    const Tool *tool = &tools[c->id];
    c->n[Step] = c->n[Clicks] = c->n[MacBinary] = 1;
    c->n[TimeoutMs] = 3000;
#ifdef CLASSIC_MCP
    c->n[StableMs] = 500;
    if (c->id == T_WaitVolume)
        c->n[TimeoutMs] = 10000; /* CD spin-up and Finder mounting can exceed three seconds. */
#endif
    c->n[Limit] = 32;
    c->n[Length] = 16384;
    c->s[Modifiers] = "";
    c->s[App] = "Finder";
    c->s[FileType] = "????";
    c->s[Creator] = c->id == T_WriteText ? "ttxt" : "????";
    if (args && !object(args))
        return false;
    size_t i, max;
    yyjson_val *key, *v;
    if (args)
        yyjson_obj_foreach(args, i, max, key, v) {
            int f = 0;
#ifndef CLASSIC_MCP
            if (c->id != T_Targets && yyjson_equals_str(key, "target"))
                f = Target;
#endif
            for (int j = 0; tool->fields[j]; j++) {
                int candidate = field_at(c->id, j);
                if (yyjson_equals_str(key, names[candidate]))
                    f = candidate;
            }
            if (!f || !value(c, f, v))
                return false;
            c->present[f] = true;
        }
    for (int j = 0; tool->fields[j]; j++)
        if (tool->fields[j] > 0 && !c->present[tool->fields[j]])
            return false;
#ifdef KIT_HTTPS
#ifdef CLASSIC_MCP
    if (c->id == T_WaitFile)
        return c->n[FileState] == 2 ? c->n[StableMs] <= c->n[TimeoutMs] : !c->present[StableMs];
    if (c->id == T_Screen || c->id == T_WaitScreen)
        return c->n[ScreenWindow] ? !(c->present[X] || c->present[Y] || c->present[Width] || c->present[Height])
                                  : !(c->present[Title] || c->present[Owner]);
    if (inventory_tool(c->id) || c->id == T_Resources)
        return c->n[Limit] <= MaxInventory;
    if (c->id == T_Dictionary)
        return c->present[Path] != c->present[App];
    if (c->id == T_ExecuteScript)
        return c->n[TimeoutMs] >= 100;
    if (c->id == T_WaitVolume)
        return c->present[Name] != c->present[PreviousNames];
#endif
    if (c->id == T_Search)
        return !(c->present[Name] && c->present[NamePattern]) &&
               (c->present[Name] || c->present[NamePattern] || c->present[Extension] ||
                c->present[FileType] || c->present[Creator]);
#endif
    return c->id != T_Launch || c->present[Path] != c->present[Creator];
}

/* This module is intentionally absent from the two-tool NativeLab binary. No caller-supplied
   flags, bearer, headers, or JSON fields can assert a secure connection. */
#ifdef KIT_HTTPS
#include "secure.h"
#else
static bool secure_session(void) {
    return false;
}
static bool remote_consent(void) {
    /* Local consent to a fixed test run never authorizes remote calls. */
    return false;
}
#endif
static bool busy;
#ifdef KIT_OFFLINE
static bool fixture;
#endif
bool kit_live(void) {
#ifdef KIT_OFFLINE
    if (fixture)
        return busy && bench_consent();
#endif
    return busy && secure_session() && remote_consent();
}
static bool respond(yyjson_val *method, yyjson_val *params, const char *encoded, int code, bool modern,
                    Output *out) {
    Call call = {0};
    bool list = yyjson_equals_str(method, "tools/list");
    if (!code && list && yyjson_obj_get(params, "cursor"))
        code = -32602;
    if (!code && !list) {
        if (!yyjson_equals_str(method, "tools/call"))
            code = -32601;
        else {
            call.id = tool_id(yyjson_obj_get(params, "name"));
#ifdef CLASSIC_MCP
            activity_tool(call.id);
#endif
            if (call.id == ToolCount || !arguments(&call, yyjson_obj_get(params, "arguments")))
                code = -32602;
        }
    }
    puts_json(out, "{\"jsonrpc\":\"2.0\",\"id\":");
    puts_json(out, encoded ? encoded : "null");
#ifdef CLASSIC_MCP
    if (code)
        activity_rpc_error(code, "Invalid tool request");
#endif
    if (code)
        print_json(out, ",\"error\":{\"code\":%d,\"message\":\"Invalid tool request\"}}", code);
    else {
        puts_json(out, ",\"result\":{");
        if (modern) {
            puts_json(out, "\"resultType\":\"complete\",");
            if (list)
                puts_json(out, "\"ttlMs\":0,\"cacheScope\":\"private\",");
        }
        if (list)
            catalog(out);
        else if (!out->failed && kit_live())
            run_tool(&call, out);
        puts_json(out, "}}");
    }

    return !out->failed && kit_live();
}
#ifdef KIT_HTTPS
/* The TLS handler already validated the envelope, ID and protocol headers.
   Never compile a raw request or local fixture entry point into this app. */
bool kit_secure_parsed(yyjson_val *root, const char *id, bool modern, Output *out) {
    if (busy || !root || !id || !out || !out->write || !secure_session() || !remote_consent())
        return false;
    busy = true;
    bool ok =
        respond(yyjson_obj_get(root, "method"), yyjson_obj_get(root, "params"), id, 0, modern, out);
    busy = false;
    return ok;
}
#else
static uint64_t pool[4096];
static bool request(char *input, size_t length, Output *out, bool local) {
    if (busy || !input || !out || !out->write || length > KitLimit)
        return false;
#ifdef KIT_OFFLINE
    fixture = local;
#else
    (void)local;
#endif
    busy = true;
    if (!kit_live()) {
        busy = false;
#ifdef KIT_OFFLINE
        fixture = false;
#endif
        return false;
    }
    yyjson_alc alc;
    yyjson_alc_pool_init(&alc, pool, sizeof pool);
    memset(input + length, 0, YYJSON_PADDING_SIZE);
    /* A large upload is mostly one base64 string. Avoid yyjson's initial
       value count estimate based on the total byte count. Enforce the
       single-message boundary ourselves, including embedded NULs. */
    yyjson_doc *doc =
        yyjson_read_opts(input, length, YYJSON_READ_INSITU | YYJSON_READ_STOP_WHEN_DONE, &alc, NULL);
    if (doc) {
        size_t i = yyjson_doc_get_read_size(doc);
        while (i < length &&
               (input[i] == ' ' || input[i] == '\t' || input[i] == '\r' || input[i] == '\n'))
            ++i;
        if (i != length)
            doc = NULL;
    }
    yyjson_val *root = yyjson_doc_get_root(doc), *method = yyjson_obj_get(root, "method"),
               *id = yyjson_obj_get(root, "id"), *params = yyjson_obj_get(root, "params");
    bool valid = object(root) && yyjson_equals_str(yyjson_obj_get(root, "jsonrpc"), "2.0") &&
                 yyjson_is_str(method) && !yyjson_obj_get(root, "result") &&
                 !yyjson_obj_get(root, "error") &&
                 (yyjson_is_int(id) || (yyjson_is_str(id) && yyjson_get_len(id) <= 128)) &&
                 (!params || object(params));
    char *encoded = valid ? yyjson_val_write_opts(id, 0, &alc, NULL, NULL) : NULL;
    int code = !doc ? -32700 : !encoded ? -32600 : 0;
    bool ok = respond(method, params, encoded, code, false, out);
    memset(pool, 0, sizeof pool);
    busy = false;
#ifdef KIT_OFFLINE
    fixture = false;
#endif
    return ok;
}
bool kit_remote(char *input, size_t length, Output *out) {
    return request(input, length, out, false);
}
#ifdef KIT_OFFLINE
bool kit_fixture(char *input, size_t length, Output *out) {
    return request(input, length, out, true);
}
#endif
#endif
