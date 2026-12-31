<p align="center">
  <img src="assets/sprout/readme.svg" width="128" height="128" alt="">
</p>

<h1 align="center">Sprout</h1>

Sprout is a native [Model Context Protocol](https://modelcontextprotocol.io/) server for PowerPC Macs running Mac OS 9. Its **57 tools** let an MCP client see the screen, control the mouse and keyboard, launch applications, transfer files and run AppleScript. One Mac application handles everything over HTTP or HTTPS on your local network. No helper or shared folder is required.

[Install](#install) · [Request log](#request-log) · [Connect](#connect-a-local-client) · [Tools](#tools) · [Build](#build-from-source) · [Test](#tests) · [Detailed guide](docs/sprout.md)

![Sprout running in an isolated Mac OS 9 guest](docs/sprout-status.png)

> **Private LAN only.** By default the application opens stopped and uses unencrypted HTTP without authentication. When the server is running, anyone on the allowed subnet can operate the Mac and run **AppleScript with your privileges**. Only use trusted clients on an isolated network. For private work, enable **HTTPS and a bearer token**.

## Install

1. Download [**Sprout-0.5.6.bin**](https://github.com/georgebohnisch/sprout/releases/download/v0.5.6/Sprout-0.5.6.bin) from [GitHub Releases](https://github.com/georgebohnisch/sprout/releases/tag/v0.5.6) or [build the MacBinary package](#build-from-source).
2. Copy the intact MacBinary file to the Mac. Expand it on a local hard disk with StuffIt Expander. Keep both forks intact. Copying the bare data fork can produce a generic document that won’t launch.
3. Open **Sprout**, review **Edit → Preferences…** and click **Start Server**. Select the status window and press Command-C to copy its URL. **Stop Server** disconnects clients and leaves the application open. Command-Q quits.

To check which version is running, choose [**About Sprout…**](docs/sprout.md#about-sprout) from the Apple menu or press Command-I.

**Compatibility.** Sprout requires a PowerPC Mac, Open Transport TCP/IP and a writable local System Folder. All 57 tools passed on Mac OS 9.2.1 in QEMU with 96 MiB of RAM. Mac OS 8 compatibility is unverified. There is no 68K build.

## Preferences

![Sprout Preferences with General selected](docs/sprout-preferences.png) ![Appearance showing Classic and all 13 iMac G3 icons with Blueberry selected](docs/sprout-appearance.png)

You can use **Appearance** and [Updates](docs/sprout-software-update.png) while the server runs. To edit **General**, stop the server first and restart it after saving. **OK** saves your changes. **Cancel** discards them.

| Option | Default | How it works |
| --- | --- | --- |
| Port | 19862 | Enter 1–65535 in decimal. A busy port fails visibly. Update your client to match. |
| Use HTTPS | Off | Export the public CA and verify its fingerprint on each client. Only the selected transport listens. |
| Require bearer token | Off | Use **Show** to read the token and **New Token** to replace it. Send it in the Authorization header on every request. HTTP exposes tokens to observers. |
| Launch at startup | Off | Puts an alias in Startup Items so Finder opens Sprout when the Mac starts. |
| Start server on launch | Off | Starts listening with the saved settings each time Sprout opens. |
| [Appearance](docs/sprout.md#application-icon) | Classic | Choose the classic Sprout icon or one of 13 iMac G3 colors and patterns. |
| [Automatically check for updates](docs/sprout.md#software-updates) | On | Check GitHub at launch and once a day while Sprout is open. |

Click the blue version notice in Server Status to open **Updates**, or choose **File → Check for Updates…** (Command-U) to check now. Checks and downloads always use HTTPS, even if the server uses HTTP. Choose **Download…** to save the verified MacBinary or **Copy Link** for the release page.

For hands-free startup, enable both startup options and click **OK**. Click **Start Server** or relaunch Sprout to start listening. If the network changes while Sprout is running, restart the server locally.

Preferences shows the certificate expiry date. To renew, choose **Replace Keys…** and click **OK**. Export the new public CA and [verify it on each client](docs/sprout.md#client-trust). For a clock warning, correct the Mac’s date and time zone first and choose **Retry Clock**. Command-L starts or stops the server from Server Status. Command-S has no server action.

## Request log

Click **Show Log** or choose **Window → Request Log** (Command-2) to see the time, client IP address, method or tool, and result of each request. Starting the server leaves the log window closed unless you’ve already opened it.

![Request Log with a failed read_text call selected above several successful requests](docs/classic-log.png)

Double-click a row or click **View Request** to see the indented, syntax-highlighted JSON. Failed requests open on the [error message](docs/sprout.md#inspect-a-failure). Click **Request** to see the saved body, as shown here for a missing file. Select text and press Command-C to copy it with indentation. **Copy All** copies the full saved request with its original spacing.

![Request Detail showing formatted JSON with the missing file path highlighted in green](docs/sprout-request-detail.png)

**Log storage.** Sprout saves accepted request bodies in plaintext in the Mac’s Preferences folder, even when the log window is hidden. They can contain uploads, typed text and AppleScript source. Sprout excludes HTTP headers and rejected request bodies. Entries persist until you confirm **Clear Log**. [Privacy and recovery](docs/sprout.md#log-storage-and-recovery)

## Connect a local client

Choose a client that can reach the Mac directly on the same subnet. For factory settings, replace the example documentation address below with the **displayed URL**. Run only the command for your client. These examples register a server in [Claude Code](https://code.claude.com/docs/en/mcp) or [Codex CLI](https://developers.openai.com/codex/mcp/).

```sh
claude mcp add --transport http sprout http://192.0.2.9:19862/mcp
codex mcp add sprout --url http://192.0.2.9:19862/mcp
```

For HTTPS, export `Sprout.pem` in Preferences and follow [the client trust instructions](docs/sprout.md#client-trust) before connecting. Use the displayed DNS name and verify the public CA independently. No client certificate is required. For bearer mode, supply the token privately. See [Claude Code JSON, Codex and Windows examples](docs/sprout.md#connection-examples). Omit Authorization completely in anonymous mode.

The QEMU tests use the official TypeScript MCP client. CLI examples describe configuration and do not establish desktop or cloud connector support. A cloud-only connector cannot directly reach this private listener.

### Try it

- “Show this Mac’s IP address, subnet mask and router. Is it using DHCP?”
- “Ping the Mac, show its free disk space and take a quarter-resolution screenshot.”
- “Activate SimpleText, wait for the document window, then list its Edit menu shortcuts.”
- “After I click Mount, wait for the new CD to appear and list its top-level files.”
- “In the folder I specify, find files created by SimpleText. Copy one to an unused name and verify both fork lengths.”

For example, a client can call `screenshot` with `{"max_width":320,"color":"indexed"}`, then `screenshot` with `{"x":16,"y":48,"width":320,"height":120}` for detail. Use full-resolution coordinates for input even after a preview.

## Tools

Each server URL controls one Mac. The names below match `tools/list`. The [native descriptors](native/kit/schema.c) specify the exact inputs. Clients can add their own namespace.

### Mac and session

| Tool | Purpose |
| --- | --- |
| `ping` | Check that the server can dispatch a tool. |
| `get_status` | Check the Mac OS version, front app, memory, uptime, screen and pointer. |
| `get_system_info` | Inspect reported CPU, clock, memory, disks and displays. Unavailable values are null. |
| `get_network_info` | Read the active IPv4 address, subnet mask, gateway, primary DNS, MAC address, MTU and DHCP details. [Fields and limits](docs/native-extensions.md#network-information) |
| `list_processes` | List running applications, creator codes and memory use. |

### Windows, menus and dialogs

| Tool | Purpose |
| --- | --- |
| `screenshot` | Capture a screen, rectangle or visible front window. Use `max_width`, `step` 2 or 4, `mono` or `indexed` color, or skip unchanged images. |
| `wait_for_screen_change` | Wait for sampled pixels to change without sending another PNG. |
| `list_windows` | List visible foreground windows and bounds. |
| `get_front_state` | Read the front app, window, menu titles, standard controls and static dialog text in one call. |
| `get_front_window` | Identify the front process and its front visible window. |
| `wait_for_window` | Wait for an optional exact owner and title with a bounded timeout. |
| `wait_for_dialog` | Wait for a standard foreground dialog. |
| `get_window_controls` | Inspect accessible standard controls, labels and bounds. Custom drawing may be absent. |
| `get_dialog_text` | Read the front dialog’s static message text, excluding editable fields. |
| `click_control` | Click a unique visible, enabled standard button, checkbox or radio by label. |
| `get_menu_state` | Inspect a foreground menu item’s enable flag, checkmark and shortcut. |
| `list_menus` | List menu titles for the foreground application. |
| `get_menu_items` | Read a menu’s commands and keyboard shortcuts, marking those with uncertain modifiers. |
| `menu_select` | Invoke a unique item with an unambiguous Command shortcut. |

### Input and clipboard

| Tool | Purpose |
| --- | --- |
| `mouse_move` | Position the pointer in full-resolution coordinates. |
| `click` | Click below the menu bar. Use a shortcut for menu commands. |
| `mouse_drag` | Drag between two screen points. |
| `key_press` | Send a US key with optional cmd, shift, opt or ctrl modifiers. |
| `type_text` | Type Mac Roman text into the foreground application. |
| `get_clipboard` | Read up to 32 KiB of plain TEXT scrap. |
| `set_clipboard` | Replace the clipboard with Mac Roman text. |

### System inventory

| Tool | Purpose |
| --- | --- |
| `list_extensions` | List files in the enabled and disabled Extensions folders. |
| `list_control_panels` | List files in both Control Panels folders. |
| `list_scripting_additions` | List files in Scripting Additions. |
| `list_fonts` | List registered font families and inspect their font files. |

All four accept `{}` for a compact list, an optional exact `name` (ignoring case) and `detailed` (default `false`). For example, call `list_control_panels` with `{"name":"TCP/IP","detailed":true}`. Pass `nextOffset` as `offset` until it is null. [Details and limits](docs/native-extensions.md#system-inventory).

### Applications

| Tool | Purpose |
| --- | --- |
| `get_application_info` | Inspect an application’s version, architecture indicators and memory settings. |
| `wait_for_process` | Wait for an exact process name to be running or exited. |
| `launch_app` | Launch by full HFS path or four-character creator code. |
| `activate_app` | Bring a running app forward and verify the front process. |
| `open_document` | Send a document to Finder or a running app. |
| `quit_app` | Send a normal quit request. Verify exit or check for a pending dialog. |
| `send_appleevent` | Send a supported open-application or quit event. |
| `get_script_dictionary` | Inspect an installed application’s AppleScript commands and object classes. |
| `execute_applescript` | Run trusted AppleScript and return its result or error. [Examples and limits](docs/native-extensions.md#applescript) |

[AppleScript](docs/native-extensions.md#applescript) is available through the same server controls as every other tool. Use `get_script_dictionary` with `{"app":"Finder"}` to look up commands. Try `execute_applescript` with `{"source":"return 6 * 7"}` for a harmless check. Running a script requires the AppleScript extension. A script can change files and control other applications. Enable HTTPS and bearer authentication before starting, and check the outcome of a timed-out script before trying again.

### Files and source code

Use colon-separated HFS paths such as `Disk:Projects:Example.txt`. Folder paths end in a colon for listing and search. The tools access the classic Mac’s files. The caller supplies or consumes transfer bytes.

| Tool | Purpose |
| --- | --- |
| `wait_for_file` | Wait for a file to exist, be absent or stay stable. Missing parent folders count as absent. |
| `get_file_info` | Inspect a file’s Finder flags, identifiers, dates and fork lengths. |
| `list_resources` | Page through resource types, signed IDs, names, attributes and sizes. |
| `get_resource` | Read raw resource bytes by type and signed ID, with optional byte ranges. |
| `compare_files` | Compare the data and resource forks separately, byte for byte. |
| `edit_text` | Replace one unique literal in a classic TEXT file with a staged save. |
| `get_volumes` | List mounted volumes and free space. |
| `wait_for_volume` | Wait for a volume to mount or unmount by name or compare with a previous list. |
| `list_folder` | Page through entries, Finder metadata and fork lengths. |
| `search_files` | Search an explicit folder by name, pattern, type, creator or extension with bounded depth and results. |
| `create_folder` | Create a directory in an existing parent. |
| `copy_file` | Copy both forks and Finder metadata to an unused path. |
| `rename_file` | Give a file a new leaf name in the same directory. |
| `move_file` | Move a file on one volume without replacing another file. |
| `read_text` | Read a Mac Roman range as text with LF line endings. |
| `write_text` | Write Mac Roman with CR line endings. Explicit replacement preserves resources. |
| `upload_file` | Send ordered base64 chunks of up to 32 KiB decoded. Set total for multi-call uploads. |
| `download_file` | Decode the returned base64 and continue from nextOffset until eof. |

See [automation, capture and development examples](docs/native-extensions.md#automation-and-development) for safe click guards, change signatures, raw resource access and editing limits.

MacBinary transfers preserve resource forks by default. A filename is a label. Use raw mode only for data-only files. See the [transfer contract](docs/native-extensions.md#file-transfers) and [window and filesystem limits](docs/native-extensions.md).

After triggering a mount, call `wait_for_volume` with `{"name":"Game CD","timeout_ms":10000}`. After ejecting it, use `{"name":"Game CD","state":"unmounted"}`. Volume waits default to ten seconds. Set `timeout_ms` to zero for an immediate check. If the label is unknown, [pass the volume names from before the action](docs/native-extensions.md#waiting-for-a-volume).

## How it works

```text
Local MCP client → HTTP/1.1 POST /mcp → Sprout on PowerPC
                                        ├── Open Transport, optional TLS 1.3
                                        ├── JSON-RPC, tool schemas, disk journal
                                        └── Mac Toolbox and Finder
```

The application is C with Rez resources. [System inventory](native/classic/inventory_mac.c) uses the Folder, Resource, Process and Font Managers. [AppleScript](native/classic/script.c) uses the installed Open Scripting Architecture component. [Dictionary lookup](native/classic/dictionary.c) reads static `aete` resources without launching the application. [Open Transport](native/transport.c) binds one private interface. [HTTP parsing](native/http.c) checks the authority, origin and credentials before [MCP dispatch](native/rpc.c). [Native tools](native/kit) call the [Mac Toolbox](guest) directly. The event loop handles one request at a time and yields to Mac OS. Screenshots stream to PNG one row at a time. File operations, screen capture, search and inventory use [one shared 32 KiB workspace](native/kit/workspace.h). The log keeps 64 index entries in memory and pages request details from disk.

The [PowerPC build](native/secure/CMakeLists.txt) links yyjson for JSON, zlib for PNG, Mbed TLS and TF-PSA-Crypto for HTTPS, and Monocypher for credential checks and memory wiping. The [update checker](native/classic/updates.c) uses [ClassicNet](https://github.com/yllan/ClassicNet) for HTTP and shares Sprout’s existing Open Transport and Mbed TLS code. The host uses Python and Pillow to package the [32-pixel Finder icon](assets/sprout/mark-32.png) and [16-pixel menu icon](assets/sprout/mark-16.png). Each is drawn at its final size using the Macintosh system palette. Python and Node are also used for tests. Neither runs in the server.

## Build from source

Use a modern macOS build machine with Xcode Command Line Tools, Git, CMake, Ninja, Node 22, Python 3.11+ and the [Retro68 build prerequisites](https://github.com/autc04/Retro68#building-from-source). Start with a fresh checkout of [georgebohnisch/sprout](https://github.com/georgebohnisch/sprout) and run the following commands from its root. The [toolchain script](tools/toolchain.sh) pins Retro68 and builds the PowerPC compiler and open Multiversal interfaces. The [application build](tools/classic-build.sh) verifies the source archive hashes.

```sh
mkdir -p scratch
tools/toolchain.sh
export RETRO68="$PWD/scratch/retro68-ppc"
export RETRO68_SOURCE="$PWD/scratch/Retro68"
export MONO_ARCHIVE="$PWD/scratch/monocypher-4.0.3.tar.gz"
python3 -m venv scratch/build-env
export ICON_PYTHON="$PWD/scratch/build-env/bin/python"
"$ICON_PYTHON" -m pip install Pillow==13.0.0
curl -fLsS https://codeload.github.com/ibireme/yyjson/tar.gz/refs/tags/0.11.1 -o scratch/yyjson-0.11.1.tar.gz
curl -fLsS https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-4.1.2/mbedtls-4.1.2.tar.bz2 -o scratch/mbedtls-4.1.2.tar.bz2
curl -fLsS https://codeload.github.com/yllan/ClassicNet/tar.gz/aed0d5076f4eb024118f96b4fc8ff5652c5b83e5 -o scratch/classicnet.tar.gz
curl -fLsS https://codeload.github.com/smuellerDD/jitterentropy-library/tar.gz/e783cf1c450bce4d72f95c9f9c84546a6094976a -o scratch/jitterentropy-3.7.0.tar.gz
curl -fLsS https://monocypher.org/download/monocypher-4.0.3.tar.gz -o "$MONO_ARCHIVE"
tools/classic-build.sh
"$ICON_PYTHON" -IB tests/classic_icons.py
node tools/classic-stage.mjs preview
```

[version.h](native/classic/version.h) supplies the app and package version. Keep its Finder BCD value in sync when changing versions. The icon test checks both fields. The last command needs Node 22 and a filesystem supporting Finder metadata and resource forks. It writes a fresh `scratch/classic/preview-*/` containing the versioned MacBinary, a two-fork application, instructions and notices. It verifies both forks and prints the SHA-256. For a rebuild, retain the environment variables and rerun the last three commands.

## Tests

In the same build shell, install the test dependencies in scratch and run the host checks.

```sh
export TEST_PYTHON="$ICON_PYTHON"
"$TEST_PYTHON" -m pip install mcp==1.30.0 PyNaCl==1.6.2 jsonschema==4.26.0
npm install --prefix scratch/sdk --save-exact @modelcontextprotocol/client@2.6.0
tools/classic-unit.sh
tools/kit-test.sh
"$TEST_PYTHON" -B -m unittest discover -s tests -q
"$TEST_PYTHON" -IB tests/classic_icons.py
```

Host tests cover the MCP protocol, authorization, file transfers, screenshots, JSON formatting, log recovery, update checks and packaged resources. They also check the documentation links and tool catalog.

The [QEMU test](docs/sprout.md#reproduce-the-qemu-test) runs all 57 tools on a disposable clone of your own Mac OS 9 disk. The [volume test](docs/sprout.md#test-a-live-eject-and-remount) exercises HTTP and HTTPS with and without a bearer token while mounting and ejecting a test CD.

The [icon picker test](docs/sprout.md#test-the-icon-picker) checks the actual Finder and Application menu artwork in a fresh guest, including changes made while serving. The [update test](docs/sprout.md#test-update-checks) checks GitHub from the guest and can verify a real download.

## Troubleshooting

- **No connection** — Check the green running indicator, selected port and exact URL. A network change stops the listener. The client must share the private subnet and the same /24. Start again locally and update the address or the private DNS mapping.
- **401, 403 or TLS error** — Check the token setting, exact Host, Mac clock, DNS name and verified CA. Browser Origin and proxy headers are refused. Keep certificate verification enabled.
- **A dialog is blocking other tools** — Try a full or cropped `screenshot`, `mouse_move`, a single `click` or `key_press`. Check the next screenshot before sending more input. [Modal dialog limits](docs/sprout.md#when-an-alert-holds-the-event-loop)
- **An action timed out** — Reconnect and inspect the window, process list or mounted volumes before trying again. A click may already have taken effect. A modal dialog can delay or block quit. Avoid replaying input automatically.
- **Lost a reply during an upload** — Reconnect and inspect the destination with `get_file_info` before sending more data. Verify both forks if a file was published. If no file was published, restart the transfer from offset zero with overwrite disabled. Avoid blindly repeating a chunk.
- **Missing icon** — Check that you expanded the MacBinary locally. Preserve both forks and the Finder bundle flag. Quit and reopen Sprout to refresh the Application menu icon.

## Project and credits

Sprout is licensed under the [MIT License](LICENSE). See the [third-party notices](docs/credits.md) for dependencies and their licenses. Confirm artwork permissions before public distribution.

Contributions should include a small repeatable regression, especially for UI timing, memory use or file forks. See [verification results](docs/sprout.md#verification).

Inspired by the [AgentBridge](https://github.com/SeanFDZ/agentbridge) project.
