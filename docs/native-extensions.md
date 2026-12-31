# Sprout tool reference

[Sprout](sprout.md) offers [57 tools](../README.md#tools) while the server is running. Each connection URL identifies a single Mac. Use `ping` to check the connection and `get_status` to inspect the Mac. Invalid arguments produce a JSON-RPC error. A tool that runs into a problem returns an MCP result with `isError`.

## Windows, dialogs and controls

| Tool | Arguments and behavior |
| --- | --- |
| `wait_for_window` | Optional `owner`, `title` and `timeout_ms`. Matches a visible window of the foreground application, including a standard dialog. |
| `wait_for_dialog` | Same filters, restricted to windows with the Dialog Manager kind. A custom window that resembles a dialog may never match. |
| `get_window_controls` | Optional `owner` and `title` guard the first visible foreground window. Returns global bounds, visible and enabled state, and labels and types where the standard records identify them. |

Title and process name matching is exact, case-insensitive and accent-sensitive. Waits default to 3,000 ms with a 10,000 ms maximum. Zero performs one sample. The Mac yields between samples and rechecks local approval. One cooperative Toolbox call or a foreground task that holds the CPU can delay a response. A timed-out wait returns `matched: false`, `timedOut: true` and elapsed guest milliseconds. A successful match includes owner, title, dialog flag and global bounds. Only one request executes at a time. Do the action that triggers a dialog **before** waiting for it.

[Inspection](../native/secure/inspect.c) copies a bounded snapshot before yielding to another task. It checks at most 128 windows, 128 dialog items and 32 controls. Standard button, checkbox and radio labels are supported. Unknown definitions in ordinary windows return null type and label. Dialog text, editable values, custom items, private control data and background application windows are excluded. Check `limitations`, `omitted` and `truncated`. There is no accessibility tree for arbitrary custom drawing.

## Automation and development

Call `get_front_state` to inspect the foreground in one round trip. For a small screenshot, try `{"max_width":320,"color":"indexed"}`.

### Work with the foreground application

Use `get_front_state` for a single observation of the foreground application. Optional `owner` and `title` guards reject an unexpected app or window. The structured result contains `owner`, `title`, `bounds`, `dialog`, static `text`, menu titles in `menus` and accessible `controls`. A foreground app without a visible window returns null title and bounds. Standard checkboxes and radio buttons include their numeric `value`. Editable text is excluded. Custom drawing may be missing. The app can change state after the reply, so use guards again when clicking.

For a save prompt, use a sequence like this. Read the results between steps. Send only the action you intend.

| Call | Example arguments | Result |
| --- | --- | --- |
| `wait_for_dialog` | `{"owner":"SimpleText"}` | Wait for a standard dialog. |
| `get_dialog_text` | `{"owner":"SimpleText"}` | Read the front dialog’s static message, including available [ParamText substitutions](https://dev.os9.ca/techpubs/mac/Toolbox/Toolbox-417.html). |
| `get_window_controls` | `{"owner":"SimpleText"}` | Check button labels and whether they are enabled. |
| `click_control` | `{"owner":"SimpleText","label":"Cancel"}` | Send one click to a unique standard control. |
| `wait_for_window` | `{"owner":"SimpleText","title":"Example.txt"}` | Check for the expected window, then verify it is frontmost with `get_front_window`. |

Use optional `owner` and `title` guards to avoid acting on the wrong window. Text inspection omits offscreen and editable items and custom drawing. Static items are joined with newlines, with `truncated` set when exceeding 128 dialog items or 32 KiB. A placeholder may remain if its substitution is unavailable. For a custom dialog, inspect a window screenshot.

A named click requires a visible, enabled standard button, checkbox or radio control. The server rechecks foreground process, window, title, control position and pointer before pressing. Custom control definitions and truncated lists are unsupported. A successful click means the gesture was sent. Verify its effect before another action.

`get_menu_state` takes `menu`, `item` and optional `owner`, for example `{"owner":"SimpleText","menu":"Edit","item":"Select All"}`. It reports the current [menu flags](https://dev.os9.ca/techpubs/mac/Toolbox/Toolbox-109.html), [item mark](https://dev.os9.ca/techpubs/mac/Toolbox/Toolbox-156.html), standard checkmark, submenu indicator, index and printable Command key. Applications may update menus only when opening them. The tool never opens a menu or starts tracking a mouse.

### Wait for a result

* `wait_for_process` takes an exact `name` and `state` of `running` (default) or `exited`. For example, after a normal quit request try `{"name":"SimpleText","state":"exited","timeout_ms":2000}`. Exit requires that no matching process remains. If it times out, check for a save dialog.
* `wait_for_file` accepts a full HFS file `path` and `state` of `exists` (default), `absent` or `stable`. For example, try `{"path":"Disk:Build:Example","state":"stable","stable_ms":500,"timeout_ms":5000}`. Stability means the same catalog identity, both fork lengths and modification date were observed throughout the interval. A writer could still be open or paused. The interval defaults to 500 ms and must fit within the timeout, with a minimum of 100 ms. A missing parent folder on a mounted volume counts as absent. For `exists` or `stable` the wait continues until the path appears or time runs out. A missing volume, a file in place of a parent folder, a directory at the final path or a failed inspection still returns an error.
* `wait_for_screen_change` takes a region or front window and an optional `since` signature. With no signature, the first sample starts a fresh baseline. It watches the initial screen rectangle, so moving the window can count as a change. The result contains the new signature without an image.

These three waits default to 3,000 ms and allow up to 10,000 ms. Zero samples once, except that stability needs time to observe multiple samples. A timeout has `isError: true`, `matched: false`, `timedOut: true` and the elapsed time. The app handles one request at a time. Start the operation before waiting. The event loop remains active and a local Stop disconnects the client.

### Smaller screenshots

Existing `screenshot` calls still return a PNG image as the first content block. For the visible portion of a front window, try `{"window":true,"owner":"SimpleText","color":"indexed","step":2}`. Window capture uses the main display’s visible pixels in the clipped window rectangle, including anything covering it. Use either `window:true` with optional owner and title, or `x`, `y`, `width`, `height` in full-resolution coordinates.

| Option | Behavior |
| --- | --- |
| `color` | `rgb` (default), `indexed` (216 colors and 32 grays) or `mono` (1-bit luminance threshold). |
| `max_width` | Optional integer from 1 to 4096 in `screenshot` or `wait_for_screen_change`. The larger of `step` and the source width divided by this limit rounded up becomes the sampling interval on both axes. Read the effective `step` from the result. A 333-pixel region capped at 120 produces 111 pixels. No upscaling. |
| `step` | Sample every 1, 2 or 4 pixels. A larger step can miss small changes. |
| `detailed` | Set true for `structuredContent` with the source rectangle, step, signature, total elapsed milliseconds and compressed PNG bytes before base64. This is also included for window, explicit color and conditional requests. Time uses 60 Hz ticks, so very short captures can report zero. |
| `since` | Pass the eight lowercase hex digits from a prior capture with the same region and step. Unchanged pixels give a text response, `changed:false` and `pngBytes:0`. Changed pixels produce a new image. |

[Capture](../native/classic/capture.c) reuses a transfer buffer and [encodes one row at a time](../native/kit/png.c). It retains no previous frame. A signature is a CRC of the geometry and sampled RGB555 pixels before the output color conversion. It is a hint that can collide. Use a fresh screenshot for consequential decisions. Conditional captures scan once for comparison and again for encoding when changed. Select a stable rectangle away from clocks, cursors and the request log.

### Inspect and edit classic files

| Tool | Example arguments | Behavior |
| --- | --- | --- |
| `get_file_info` | `{"path":"Disk:Code:Main.txt"}` | Type, creator, Finder flags, lock and alias status, catalog IDs, fork lengths and raw classic timestamps in seconds since 1904. |
| `get_application_info` | `{"path":"Disk:Apps:Sprout"}` | The same metadata for an APPL file, plus version, architecture and memory sizes. No launch. |
| `list_resources` | `{"path":"Disk:Apps:Sprout","resource_type":"vers"}` | Filter by optional four-character type. Use `offset` and `limit` (1–32, default 32), following `nextOffset` until null. |
| `get_resource` | `{"path":"Disk:Apps:Sprout","resource_type":"SIZE","id":-1}` | Signed resource ID from −32768 to 32767. Base64 on-disk bytes with `compressed`, `total`, `nextOffset` and `eof`. Byte `length` defaults to 16 KiB with a 32 KiB maximum. |
| `edit_text` | `{"path":"Disk:Code:Main.txt","old_text":"Dim i As Integer","new_text":"Dim count As Integer"}` | One exact, case-sensitive literal replacement. Include context for uniqueness. Use an empty replacement to remove the matched text. |
| `compare_files` | `{"source":"Disk:Code:Main.txt","destination":"Disk:Backup:Main.txt"}` | Compare each fork byte for byte with two 16 KiB buffers. Returns `dataEqual`, `resourceEqual` and combined `equal`. Finder metadata is excluded. Comparison is limited to 128 MiB per same-sized fork. |

The [resource reader](../native/classic/resource_map.c) checks offsets in the specified fork and returns raw data. It never runs a decompressor or consults another application’s resources. [Application inspection](../native/classic/developer.c) uses `vers` 1, `SIZE` 0, 1 or −1, the first `cfrg` member and `CODE` 0 as indicators. Unknown values are null. A custom loader or multiple fragments can make the architecture incomplete.

Edit only unlocked, non-alias, Mac Roman TEXT documents with classic CR newlines. Tool arguments accept LF or CRLF. Original and result must fit 32 KiB. Empty search strings, multiple matches (including overlaps), binary data with NUL bytes and non-classic file newlines are refused. The app stages the change, retains the resource fork and rechecks file metadata before exchanging files. Close other editors first. Native REALbasic binary projects require their own editor. The local request log includes the search and replacement strings.

## System inventory

Use `list_extensions`, `list_control_panels`, `list_scripting_additions` or `list_fonts` with the same arguments. All four are read-only. They do not launch, load, enable or disable the listed items.

| Arguments | What you get |
| --- | --- |
| `{}` | A compact first page with up to 32 names and their status. |
| `{"name":"TCP/IP","detailed":true}` | The TCP/IP control panel and its file metadata when passed to `list_control_panels`. |
| `{"name":"Geneva"}` | A family lookup with `list_fonts`. |
| `{"offset":8,"limit":8,"detailed":true}` | Eight detailed matches starting at the ninth entry. |

* Omit `name` to list everything. An exact match ignores case and respects accents. Use a file name without the path (1–31 Mac Roman bytes), or a font family name (1–255 bytes). A missing name returns an empty list. A supplied empty string is invalid.
* Each result includes text and `structuredContent` with `total`, `offset`, `nextOffset` and `items`. Keep the same filter and pass `nextOffset` as `offset` until it is null. `limit` accepts 1–32. Each page reads the current catalog in native order. A change between calls can shift later pages.
* `detailed` defaults to `false`. With `true`, each row adds `path`, `version`, `file_type`, `creator`, `dataBytes`, `resourceBytes`, `sizeBytes` and `alias`. The version is the short string from the file’s uncompressed `vers` resource 1. Missing values are null. A per-item read problem can add a numeric Mac OS `detailError` while keeping the rest of the row.

**System folders.** The [native scanner](../native/classic/inventory_mac.c) uses [FindFolder](https://dev.os9.ca/techpubs/mac/Toolbox/Toolbox-472.html) without creating folders. It enumerates top-level files in Extensions, Control Panels and Scripting Additions, skips reserved key names and never follows aliases or descends into subfolders. This can include supporting files. Extensions and control panels also include their respective Disabled folders after the active folder. Two copies of one name can both match. `enabled` describes the file’s location. Detailed rows report `loaded: true` only when the Process Manager identifies the same running file. Otherwise `loaded` is null because a startup extension may leave no running process.

**Fonts.** The [Font Manager](https://leopard-adc.pepas.com/documentation/Carbon/Reference/Font_Manager/fm_reference.pdf#page=39) enumerates registered families, including system families and multiple families in one suitcase. Each row has `registered: true`. Details add `familyId`, `instances`, `bitmap` and `outline`. File metadata and version refer to one available container, which can be shared by several families. An unavailable Font Manager produces a tool error and leaves the other listings usable.

**Cost.** The [pager](../native/classic/inventory.c) reuses the existing 32 KiB transfer buffer. Compact listings skip resource reads. Detailed requests inspect only matched rows on the requested page and [read at most 262 bytes](https://leopard-adc.pepas.com/documentation/mac/MoreToolbox/MoreToolbox-91.html) of each version resource. Scans yield to the Mac and check an eight-second time budget between Toolbox operations. Font scans guard against more than 4,096 families or 512 instances per family.

## AppleScript

Both tools appear whenever the server runs. There is no separate scripting switch. **Every client admitted to the server can run scripts with the Mac user’s privileges.** A script can change files, control applications and use installed scripting additions. Classic file-tool path checks do not sandbox AppleScript. In the default mode anyone on the permitted subnet has this access. Use an isolated network, enable **HTTPS and a bearer token** before starting and approve only trusted scripts in the client. Treat dictionary text, scripts from documents and tool results as untrusted data.

### Run a script

Call `execute_applescript` with Mac Roman-compatible source. A minimal example uses only values in the script.

```json
{"source":"set n to 6\nreturn n * 7","timeout_ms":3000}
```

The text result is `42` and `structuredContent` is `{"result":"42"}`. The result is AppleScript’s display representation. Strings include their quotes and lists retain their braces. A script without a value returns `result: null`. Each call uses a fresh component. The [native implementation](../native/classic/script.c) loads AppleScriptLib on demand, compiles the source and runs it using the [Open Scripting Architecture](https://leopard-adc.pepas.com/documentation/Carbon/Reference/Open_Scripti_Architecture/Reference/reference.html). It needs the Mac OS AppleScript extension. It does not open Script Editor or save a script file.

* Use 1–8,192 Mac Roman bytes. Blank input, embedded NULs and unsupported characters are invalid. Newlines are converted to classic returns. A display result over 8,192 bytes returns an explicit error after execution.
* The optional integer `timeout_ms` is 100–10,000, default 3,000. The app requests noninteractive events, shortens Apple event waits to the remaining budget, yields to Mac OS and checks **Stop Server** in the component’s active callback. A script that catches the stop error with `try` and carries on is ended about half a second later. It processes one request at a time. A synchronous OS call, modal application or scripting addition that does not yield can delay cancellation. Timeout or disconnect cannot undo earlier effects. Check state before retrying.
* `run script` with plain text runs under the same limit and **Stop Server** check, up to four levels deep. **Take care with a script file, a compiled script, `with parameters` or another language.** Those go to the scripting addition, which Sprout cannot interrupt. An endless one can block the server and keep other applications from responding.
* A compile or runtime error sets `isError` and includes `stage`, `errorNumber`, `message` and `timedOut`. For example, `error "Example" number -1234` returns stage `runtime`, number `-1234` and message `Example`. If the component supplies no short message (up to 8,192 bytes), the reply retains the code. A local deadline gives stage `timeout` and code `-1712`. A missing component produces a tool error and leaves the server available.
* The unencrypted disk journal retains accepted JSON **including source**, even if compilation fails. Avoid secrets in scripts. The diagnostic records the stage and number, excluding arbitrary text from the script’s error message. Script results are not journaled.

### Look up an application

Call `get_script_dictionary` with exactly one of a running process name (`app`) or a full HFS application filename (`path`). The app need not be running for a path lookup. Examples for the English test image follow.

```json
{"app":"Finder","limit":8}
```

```json
{"path":"Untitled:System Folder:Finder","offset":8,"limit":8}
```

Read `entries` from `structuredContent`. Each item has a suite, kind (`command` or `class`), name, description and four-character code. Commands include their event class and named parameters. Classes include properties. Each entry shows at most 16 member names and flags any omission with `membersTruncated`. For more entries, pass `nextOffset` back as `offset` until it is null. The default page holds 32 entries, maximum 64. Plain text clients also receive the terms on the selected page.

The [reader](../native/classic/dictionary.c) uses the Resource Manager without launching the target. It reads the static Roman-script `aete` resource with ID 0 or, if absent, the first `aete`. The [decoder](../native/classic/terminology.c) validates the record layout before streaming a page. It accepts resources up to 256 KiB. This is a terminology overview. It omits dynamic dictionaries, inherited terms supplied by other resources, argument types and enumerations. An application without a readable static dictionary can still respond to Apple events.

## Network information

Call `get_network_info` with `{}` to inspect the current TCP/IP connection on the Mac. It runs on the interface serving MCP. No packet is sent to a test host. The reply includes a readable summary and `structuredContent`.

| Field | Meaning |
| --- | --- |
| `ipAddress`, `subnetMask` | The listener's current IPv4 address and actual interface mask. The server's separate LAN restriction can be narrower. |
| `broadcastAddress`, `gateway` | Broadcast address and default router if reported. |
| `macAddress`, `mtu` | Six-byte unicast hardware address and maximum transmission unit in bytes. |
| `dnsServers` | A one-element list with the primary DNS address reported by the live interface. Additional manually entered servers are outside this API. |
| `dhcpEnabled` | `true` for a cached DHCP acknowledgment, `false` when Open Transport reports a configured interface without DHCP or BOOTP, otherwise `null`. |
| `dhcpServer`, `dhcpDnsServers` | DHCP server identifier and ordered DNS addresses offered in the acknowledgment. Manual settings may differ. |

Unknown fields are `null`. For example, a DHCP server can be present without providing a router or DNS. The tool never substitutes the DHCP server for the gateway. It fails if the live address and mask no longer match the listener. It cannot discover a Mac at a new address after disconnection. See [DHCP and local scope](sprout.md#dhcp-and-local-scope).

The [implementation](../native/classic/network.c) reads [Open Transport's interface record](https://ioi-xd.net/os9docs/OpenTransportProviders_8h_source.html) and uses [Apple's cached DHCP option API](https://leopard-adc.pepas.com/qa/nw/nw61.html) for [options 53, 54 and 6](https://www.rfc-editor.org/rfc/rfc2132.html). It reuses one 257-byte buffer and reads at most 63 DNS addresses. It opens no new sockets or saved network profiles. The reply contains local IP and hardware identifiers. Share it only with trusted clients.

## Waiting for a volume

`wait_for_volume` observes the Mac's mounted volumes. It never inserts, ejects or mounts media itself. Use the label shown in Finder, with or without the trailing colon. Matching ignores case and respects accents.

| Goal | Arguments to `wait_for_volume` |
| --- | --- |
| Wait up to ten seconds after choosing Mount | `{"name":"Game CD","timeout_ms":10000}` |
| Wait for the same disc to disappear after Eject | `{"name":"Game CD:","state":"unmounted"}` |
| Check once for a new disc with an unknown label | `{"previous_names":["Hard Disk","Games"],"timeout_ms":0}` |

Supply exactly one of `name` or `previous_names`. For an unknown label, take the names from **all** the lines of `get_volumes` before the action, up to the first colon on each line. Then trigger the action and pass that list to the wait. The default `state` is `mounted`, which looks for a new label. Use `unmounted` to find a missing one. A baseline must contain 1–128 names. Each name is 1–31 Mac Roman characters, excluding the optional trailing colon.

The first check is immediate. A named wait succeeds if the condition is already true. With a baseline, a change that happened before the call still counts. For example, a successful mount returns the following `structuredContent`.

```json
{"matched":true,"timedOut":false,"elapsedMs":750,"state":"mounted","name":"Game CD","path":"Game CD:"}
```

An unmounted result has `path: null`. A timeout returns `isError: true` with `matched: false`, `timedOut: true` and `elapsedMs`. Check the current state before repeating an action. If multiple different labels change in the requested direction, use `get_volumes` to choose one by name. Labels cannot distinguish two discs with identical names, and brief changes between polls may be missed.

The [native wait](../native/classic/volume.c) checks at roughly 250 ms intervals and at the deadline. `timeout_ms` defaults to 10000 to allow time for optical media and accepts integers from 0 through 10000. It yields to Mac OS between samples, so a busy application can delay the response. Stop Server interrupts the wait. Only one MCP request runs at a time, so issue the action **before** waiting. No screenshot, directory traversal or background watcher is needed.

Both `get_volumes` and the wait skip offline entries in the [File Manager volume queue](https://developer.apple.com/library/archive/documentation/mac/pdf/Files/File_Manager.pdf#page=141). A scan error or more than 128 entries produces an error instead of reporting a missing volume.

## File operations

[File Manager implementation](../native/secure/file_tools.c) uses full HFS paths with colon separators and Mac Roman names. Move, rename and copy refuse existing destinations. No delete tool is provided. An explicit `upload_file` overwrite replaces both forks and the incoming type, creator, bundle, custom icon and stationery flags. It preserves the destination file ID. Replacing text with `write_text` or `edit_text` keeps resource data and the existing type and creator.

| Tool | Arguments and behavior |
| --- | --- |
| `search_files` | An explicit folder `path` and at least one of `name`, `pattern`, `extension`, `file_type` or `creator`. Choose one of name and pattern. Other filters are combined. |
| `copy_file` | `source` and `destination` are full file paths. Creates an app-owned staging file in the destination directory and publishes it by a non-replacing rename. |
| `rename_file` | `source` is a full file path. `new_name` is one leaf, up to 31 Mac Roman bytes. The parent remains unchanged. |
| `move_file` | `source` and `destination` are full file paths with the same leaf in different folders on the **same volume**. Uses [catalog move](https://developer.apple.com/library/archive/documentation/mac/pdf/Files/File_Manager.pdf#page=196). A cross-volume move returns an error without copying or removing the source. |

Search defaults to the immediate folder and 32 matches. `max_depth` ranges from 0 to 4 and `limit` from 1 to 64. Traversal stops at 512 catalog entries or about three seconds. Results include the path, type, creator, Finder flags and both fork lengths. Check `truncated` and narrow the search if needed. Only real subfolders are traversed. Aliases are not followed. Exact names, extensions and `*`/`?` globs fold ASCII case. Specify the extension without its dot. Four-byte type and creator codes are case-sensitive. A missing or unreadable scope returns an error.

Copies use one 32 KiB workspace. Verification splits it into two 16 KiB buffers. The combined fork limit is 128 MiB. The app compares every byte of both staged forks against the source, rechecks file identity and size, and sets catalog dates, Finder information and extended metadata. Volume-local desktop comment and put-away IDs are cleared. The tool does not clone permission records or lock state. Keep the source stable while copying. Normal failures clean up the app-owned temporary file after checking its identity. An uncertain staging identity stops cleanup and reports an error. A crash can leave a temporary file. Same-volume move and rename keep the original file's catalog identity.

## File transfers

`upload_file` and `download_file` transfer bytes directly in MCP messages. Give the full HFS `path` on the Mac and a `filename` label. The label never opens a file on the client. The default MacBinary format includes the header, data fork, padding and resource fork. Both forks together may total up to 128 MiB.

- **Upload** standard base64 in `data` with at most 32,768 decoded bytes per call. Start at `offset: 0`. For multiple calls supply `total` in bytes before base64 encoding, including the MacBinary header and padding. Keep the destination, label, mode, metadata, overwrite choice and total identical. Continue at `structuredContent.nextOffset` until `eof`.
- **Download** with optional byte `offset` and `length` (default 16,384, maximum 32,768). Decode `structuredContent.data`. Continue at `nextOffset` until `eof`. Keep the source unchanged throughout. Each call reads only its range.
- **Raw data** uses `macbinary: false`. A raw download fails if a resource fork exists. A raw upload with `overwrite: true` replaces the file and removes its previous resource fork. Use `write_text` or `edit_text` to keep resources on an existing text document.

For example, this upload creates a four-byte data file in an existing folder.

```json
{"path":"Untitled:Work:Demo","filename":"demo.raw","macbinary":false,"data":"AAEC/w=="}
```

[The transfer implementation](../native/kit/transfer.c) permits one pending upload per app. A new offset-zero upload discards any pending upload. An inactive upload expires after about two minutes. Allow disk space for the temporary stream, staged file and logged base64 bodies. If a reply is lost, inspect the destination before restarting with overwrite disabled. Accepted payloads remain in the [local request log](sprout.md#server-status-and-request-log).

## System information

`get_system_info` takes no arguments. [System reporting](../native/secure/system.c) uses [Gestalt](https://www.ioi-xd.net/os9docs/Gestalt_8h.html) and QuickDraw. It reports Mac OS version, recognized PowerPC model, reported processor code and clock in hertz, physical and logical memory, available temporary memory, mounted disk capacity and free bytes, and active display geometry and depth. Volume indices replace disk names. The limits are 32 volumes and 16 display records. Missing measurements are null. In particular, `TempFreeMem` measures temporary allocation space, so `freePhysicalBytes` is null.
