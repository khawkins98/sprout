# Sprout for Mac OS 9

One PowerPC application serves [57 native tools](native-extensions.md) directly to a local Streamable HTTP MCP client. It handles the network, JSON, screenshots, transfers and Toolbox calls. There is no Python bridge, shared directory, background helper, OAuth service or client certificate requirement.

**Start on a trusted, isolated LAN. Anyone on the permitted subnet can control the Mac and run AppleScript with the user's privileges in the default mode.** A fresh installation opens with **Server Stopped**, HTTP, no authentication and startup disabled. HTTP exposes the screen, clipboard, files, input and any token to observation or replay. HTTPS plus a bearer token is the recommended combination for private work. Never expose the server port to the internet or forward it through a router, proxy, tunnel or VPN.

## First launch

1. Download [Sprout-0.5.6.bin](https://github.com/georgebohnisch/sprout/releases/download/v0.5.6/Sprout-0.5.6.bin). Transfer the intact MacBinary to your Mac and expand it on a local hard disk with StuffIt Expander. Open **Sprout**.
2. Choose **Edit → Preferences…** (Command-comma) to check the URL or change settings.
3. Check that you are on a trusted private network, then click **Start Server** in the foreground status window. It starts immediately with the saved settings. In a local MCP client, select Streamable HTTP and enter the displayed URL, for example `http://192.168.1.42:19862/mcp`. Leave authentication blank for factory settings. Test with `ping`.
4. Choose **Stop Server** to close the connection and listener. The app, log and any open Preferences window stay open. To restart, choose **Start Server** locally. **File → Quit** or Command-Q exits. An OS quit event, such as system shutdown, also exits.

### Preferences

![Native Preferences showing default connection settings while running](sprout-preferences.png)

Choose **Stop Server** before editing **General**. **Appearance** and **Updates** work while serving. **OK** or Return saves changes. **Cancel**, Escape, Command-period, Command-W or the close box discards edits. Stopping the server, exporting a certificate and requesting a check take effect immediately. Neither OK nor Cancel starts the server.

| Use HTTPS | Require bearer token | How the client connects |
| --- | --- | --- |
| Off | Off | Default. Use the displayed HTTP URL without an Authorization header. All permitted peers have control. |
| Off | On | Use the HTTP URL and a bearer header. An observer can reuse this token. Choose a new one before switching to private work. |
| On | Off | Verify the server and use its HTTPS URL. Every permitted peer can still control it. |
| On | On | Verify the server and include a bearer header on each HTTPS request. |

**Port.** Stop the server. Click **Port** or press Command-P while Preferences is in front. Enter 1–65535 with decimal digits only, without a leading zero. Invalid input disables OK. The draft URL previews the change. Choose **OK**, start the server and update the client’s URL. The app requires the selected address and port and reports a bind error if they are unavailable. It never silently tries another port. HTTP and HTTPS use the same port setting, which defaults to **19862**. Changing it does not require new keys.

**Bearer tokens.** Check **Require bearer token**. Use **Show** while stopped to read the token privately. **New Token** replaces it. To supply your own, click **Change** or press Tab, then enter 32 hexadecimal digits. A valid paste clears the classic Clipboard. The token is masked on deactivation. Unchecking the option retains the last saved token. Send `Authorization: Bearer <token>` on every request, including discovery. Never put credentials in a URL. Rotate any token used over HTTP.

**HTTPS**

1. Check the Mac’s date, time and time zone. Select **Use HTTPS**.
2. Choose **Export Certificate** (Command-E) and click **OK**. Sprout saves the public CA as `Sprout.pem` on the Desktop and refuses to overwrite an existing file. Transfer it to the client and [verify the fingerprint](#client-trust) against the local display before trusting it.
3. The server uses TLS 1.3 at `https://pink-mac.home.arpa:19862/mcp`. Point that name at the IP address shown in Preferences. Only the chosen protocol listens. TLS failure never selects HTTP.

**Launch at startup** tells Finder to open the application when the Mac starts. Space toggles the checkbox when no text field is active. By itself this leaves the server stopped.

**Start server on launch** makes one attempt to start listening each time the application opens, whether opened manually or by Finder. It uses the saved port, transport and authentication settings. Enable both checkboxes to run the server at startup. Saving these choices leaves the current session stopped. To undo automatic listening, stop the server, uncheck **Start server on launch** and click **OK**.

Use automatic start only on a trusted private LAN. Each launch uses the current eligible interface. If TCP/IP is unavailable, the port is busy or the saved configuration fails validation, the server stays stopped. Correct the problem and start it locally. Neither **Stop Server** nor a network change triggers an automatic restart.

The [startup code](../native/classic/startup.c) uses the active System Folder’s Startup Items. It creates a `Sprout Startup` item and resolves the [Finder application alias](https://dev.os9.ca/techpubs/mac/Toolbox/Toolbox-459.html) in Temporary Items, then moves it into place. It checks ownership, catalog IDs, file type and target with a quick [Alias Manager search](https://leopard-adc.pepas.com/documentation/mac/pdf/Files/AliasManager.pdf). Conflicting files, duplicates and unresolved aliases are left alone. Inspection is bounded to 512 entries and 32 KiB per candidate resource fork. Turn startup off before replacing the application.

**Shortcuts.** With Server Status in front, **File → Start Server** or **Stop Server** uses Command-L. Command-L can also stop a running server from Preferences. Command-S does nothing. Command-I shows About. Both About and Clear Log allow the server to keep responding. Return confirms the front dialog, Escape or closing cancels. In Preferences, Command-T switches transport, Command-B toggles bearer authentication, Command-P selects the port, Command-G generates a token, Command-E uses the primary certificate action and Command-R previews a replacement certificate. Stop the server before changing connection settings.

### Software updates

![Updates with automatic checks selected, Check Now, Download and Copy Link](sprout-software-update.png)

**Automatically check for updates** is on by default in **Edit → Preferences… → Updates**. Sprout checks at every launch and every 24 hours while it stays open. When a newer version appears in Server Status, click the underlined notice to open **Updates** with the latest result. Clear the checkbox and click **OK** to opt out.

Checks and downloads use HTTPS even when the MCP server uses HTTP.

**File → Check for Updates…** (Command-U) checks immediately, even with automatic checks off. After a successful check, **Download…** saves the displayed release to a location you choose. Pick an unused name. Sprout verifies the byte count, SHA-256 from GitHub and MacBinary header before renaming the temporary file. Cancelling discards the partial file.

Checks fetch only the [latest stable release metadata](https://docs.github.com/en/rest/releases/releases#get-the-latest-release) from GitHub. A download requests the [matching MacBinary](https://docs.github.com/en/rest/releases/assets#get-a-release-asset) by asset ID and permits one HTTPS redirect to `release-assets.githubusercontent.com`. GitHub sees the IP address and Sprout user agent. No MCP credentials, requests or inventory are sent.

Checks allow 20 seconds and 16 KiB of metadata. Downloads use an 8 KiB disk buffer, allow five minutes in total and time out after 20 seconds without data. If a check fails, check TCP/IP, DNS and Date & Time. **Copy Link** always copies the [release page](https://github.com/georgebohnisch/sprout/releases/latest), even offline.

### Application icon

![Sprout’s Appearance tab with Blueberry selected](sprout-appearance.png)

Open **Edit → Preferences… → Appearance** and click an icon or use the arrow keys. **OK** saves the choice. **Restore Default** selects **Classic**, then **OK** applies it. **Cancel** leaves the icon unchanged.

The icon belongs to this copy of Sprout. Use a writable local disk. Sprout checks the existing icon before saving and leaves unrecognized custom artwork alone. About updates immediately. Quit to see the unstippled icon in Finder and relaunch to refresh the Application menu.

### About Sprout

Choose **Apple → About Sprout…** or press **Command-I** with Sprout in front. The version matches Finder’s Get Info and the version returned to MCP clients. The server keeps responding while the window is open. Click **OK** or press Return or Escape to close it.

![About Sprout on Mac OS 9.2.1](sprout-about.png)

### Switching applications and using menus

After `activate_app`, the server checks the front process before returning success. If a connection drops, check `get_front_window` on a new connection before issuing another action. A missing application gives a Mac OS error. When a document may still be opening, use `wait_for_window` with an owner, title and timeout.

A mouse click on a menu title can leave Mac OS 9 tracking that menu while other applications cannot respond. Sprout declines `click` in the menu bar. Use `get_menu_items`, then `menu_select` for a unique Command shortcut or `key_press` for the appropriate key combination. Applications often repeat a letter, as with Save on Command-S and Save As on Shift-Command-S, and Mac OS 9 does not tell other applications which item needs the extra key. `get_menu_items` marks a key it cannot be sure of `ambiguous` and `menu_select` declines it. Use `key_press`, for example `s` with `cmd,shift`. A menu that is already tracking may require a local Escape. Check the result before retrying a timed-out action.

After a click, drag, key, typed text, menu command or application event, Sprout sends the result with `Connection: close`. Use a fresh connection to check the outcome. A window or volume may take time to appear even if the action succeeded. If a reply is lost, check `get_window_controls` or `screenshot` before repeating the action. For a mount or eject, use [`wait_for_volume`](native-extensions.md#waiting-for-a-volume).

`quit_app` and a quit sent by `send_appleevent` acknowledge sending an Apple event. The target can ignore the event, delay exit, or display a modal dialog. Check `wait_for_process` with `state` set to `exited`, `wait_for_dialog` and the screen. A restart-only dialog may require local intervention. There is no force-quit tool.

### When an alert holds the event loop

If another program keeps control of the Mac, try `screenshot` with the full display or a region. Use full-resolution coordinates for `mouse_move` and a single `click`, or send one `key_press`. Check the next screenshot. A successful click acknowledges button-down and schedules release. It does not say the application accepted it. Return can confirm an action that changes a file. Read the prompt before choosing a response.

After about 1.5 seconds inside an idle `WaitNextEvent`, an [Open Transport system task](https://leopard-adc.pepas.com/technotes/tn/tn1033.html) can service the same listener. The timer only schedules work. The regular parser, session checks, peer restrictions and request log still apply. The app does not open an additional port. It finishes each such reply with the connection closed. Discovery and `ping` remain available. Window-based capture, double clicks, drags, typing whole strings and other tools return a busy error until normal event processing resumes.

This requires the foreground app to allow system tasks. It cannot recover a hung Mac, interrupt a tool already inside a Toolbox call or guarantee that an application honors a key. Service time is bounded. For slow links try a smaller region or `max_width`. Never replay input after a timeout without checking what happened.

### Server Status and Request Log

![Running HTTP on the isolated guest](sprout-status.png)

The 320 × 86 panel shows **Server Running** with a green lamp or **Server Stopped** with a red lamp. The lamp indicates listener state only. The status window displays the MCP URL as plain text. The two buttons control the log window and listener. Open **Edit → Preferences…** or press Command-comma for connection settings. Edit → Copy or Command-C copies the address while that window is in front. Command-L toggles the listener. There is no session expiry. Individual requests, idle sockets, incomplete uploads and waits remain bounded. Request and error counts restart when you quit.

An MCP menu query may return blank labels for dynamically drawn Apple Menu Items. Check the Apple menu locally if a label is missing.

![Client IP, method or tool, result and log controls](classic-log.png)

* Start Server leaves a closed log hidden and an open log open. **Hide Log**, the close box and Command-W hide it while logging continues. Use **Show Log** or Window → Request Log (Command-2). Command-1 selects Server Status.
* Each row shows local time, the peer IPv4 address from Open Transport, the MCP method or exact tool name, and the outcome. A proxy or QEMU forwarding may affect the peer address. Widen the window to see request size in bytes. A dash indicates no length was available.
* **Running** becomes **OK** or **Error** when an accepted operation finishes. Errors from a valid tool call retain the request. Invalid, denied and failed exchanges record diagnostic metadata without a request body. The client can send multiple requests on one connection.
* Scroll or use the arrow keys, Page Up, Page Down and Home. End resumes following new requests. **Clear Log** or Command-K asks before clearing all completed entries and saved bodies. A running request and the current counters remain. Quit keeps completed entries.

![Request Detail showing indented JSON with blue keys, green strings and purple numbers](sprout-request-detail.png)

Double-click an entry, or select it and choose **View Request** or Return. Request Detail uses two-space indentation, blue keys, green strings and purple numbers, booleans and `null`. The Mac Roman view substitutes `?` for unsupported characters. Scroll with the scroll bar, arrow keys, Page Up, Page Down, Home and End. **Previous** and **Next** or the left and right arrows change pages. Close with Command-W or Escape.

Drag to select text or press Command-A to select the displayed page. Command-C copies the formatted selection as plain text. With nothing selected, Command-C works like **Copy All**, which copies the entire original request, including its UTF-8 encoding, spacing and line endings. The receiving application may have its own encoding and length limits.

### Inspect a failure

![A missing file in Request Detail](classic-error.png)

Double-click a failed row to see the diagnostic. **Copy Error** copies only that text. A tool failure shows the exact text sent with `isError`, including the Mac OS error number when available. Choose **Request** or press the right arrow for the original accepted body. **Copy All** copies the saved body. Choose **Error** from the first body page or press the left arrow to return.

JSON-RPC failures show the numeric code, message and HTTP status. Invalid requests, denials and failed exchanges retain only the time, peer, recognized operation and a server-generated explanation. A failed TLS handshake has no HTTP status. A read timeout, a window wait timeout and a connection lost before a complete reply are different events. A local write to the connection does not prove the client received a reply.

### Log storage and recovery

Sprout saves each accepted JSON-RPC request body, up to 49,152 bytes, in the Mac’s local Preferences folder. The [journal](../native/classic/journal.c) uses hidden files named `MCP TLS Log Index` and `MCP TLS Bodies N`. The [storage adapter](../native/classic/journal_mac.c) checks ownership and file headers. Sprout reserves these names so the MCP file tools cannot open them.

**Privacy.** Anyone with desktop access can read the log. It stores unencrypted paths, uploads, typed input, clipboard contents and scripts. HTTP headers, rejected or malformed bodies, successful responses and server keys stay out of the log. Sprout masks the exact configured bearer token in saved bodies. Other secrets in request data may remain visible.

Entries persist across launches and never expire automatically. **Clear Log** removes completed entries and their bodies after confirmation. It leaves the Clipboard, backups and unallocated disk space untouched.

The [index cache](../native/classic/activity.c) holds 64 rows (1,792 bytes) and one in-progress record. A single fixed 48 KiB staging buffer preserves the body while the parser works in place. Request Detail formats one 2 KiB page at a time using under 9 KiB of temporary space in addition to TextEdit. Indentation stops growing after 12 levels. Pages with more than 128 colored spans retain indentation in plain text. If a page expands past 8 KiB or memory is low, the viewer falls back to the original page. Copy All temporarily allocates up to one full request. No background log scan is needed at launch. Each entry costs 28 index bytes plus the saved body length and up to 319 diagnostic bytes. Body files roll over before the classic signed 32-bit file offset limit. The same limit permits about 76 million index entries. There is no automatic eviction.

Monitor free space. **Log error** in Server Status indicates a recording or retrieval failure. For example, `-34` means the log is full or the disk ran out of space. The server continues to respond and a failed append can leave a gap. Free space or clear the log, then check the next entry. A log error stays visible until Clear Log succeeds or the app reopens the files successfully. If corruption or a file conflict prevents opening the journal, quit and check the volume before moving those files aside. Keep any saved copy private.

If a write stops partway through the last entry, Sprout checks the preceding entry and body length before trimming the incomplete record. The last request may be lost. **Clear Log** can reset damaged rows after Sprout validates file ownership and headers. It cannot repair a foreign file or an invalid header.

## Client trust

Keep all clients and the Mac on the same trusted private subnet. Never publish the port, configure router forwarding or use a public tunnel. There is no discovery service, UPnP mapping or alternate listener.

1. Compare the **certificate** SHA-256 fingerprint to both lines in the Mac's local Preferences window. Ignore colons and case. A hash of the text file itself will differ. Reject any mismatch, including when the file arrived via a trusted share. The commands below use [OpenSSL x509](https://docs.openssl.org/3.0/man1/openssl-x509/) or Node 22. Run one from the directory containing the exported PEM.
2. Give the verified file to the individual client. Keep TLS validation on. A CA trusted by a whole OS or process can affect other connections too. Prefer an isolated client profile and protect the PEM from substitution.
3. Map `pink-mac.home.arpa` to the IP displayed by Sprout in private DNS, or add a hosts entry on the client. For example, `192.168.1.42 pink-mac.home.arpa`. On macOS and Linux the file is `/etc/hosts`. On Windows it is `%SystemRoot%\System32\drivers\etc\hosts`. Use the real current address. Keep the URL `https://pink-mac.home.arpa:19862/mcp`. The certificate identifies this DNS name. TLS clients should use it even when the address changes. The name uses the [private home namespace](https://www.rfc-editor.org/rfc/rfc8375.html).
4. Enable certificate verification and use the same DNS name in the URL. If **Require bearer token** is checked, set the Authorization header on every request. With that option off, omit Authorization entirely. Unexpected, duplicated or malformed credentials fail.

```sh
# macOS or Linux with OpenSSL
openssl x509 -in Sprout.pem -noout -fingerprint -sha256

# Windows PowerShell, macOS or Linux with Node 22
node -e "console.log(new (require('node:crypto').X509Certificate)(require('node:fs').readFileSync('Sprout.pem')).fingerprint256)"
```

### Connection examples

These are **local client** examples. A cloud-only connector cannot reach a private LAN address. The guest accepts native clients without an Origin header. Avoid browser connectors or public forwarding. MCP traffic can stay local while a client still sends results to its model provider. Consider what is visible on the Mac before giving an agent control.

For the factory mode, substitute the actual HTTP URL in either client. In the Claude Code JSON below remove the `headers` property and the preceding comma. In the Codex command omit `--bearer-token-env-var SPROUT_TOKEN`. No CA variables are needed for HTTP. In HTTPS mode without a token, keep CA trust and omit the token options. When connecting over HTTP with a token, use a disposable secret appropriate for an isolated lab.

```sh
# Example only. These commands would register the server in the chosen client.
claude mcp add --transport http sprout http://192.168.1.42:19862/mcp
codex mcp add sprout --url http://192.168.1.42:19862/mcp
```

The following examples use **HTTPS with a token**. The [QEMU suite](#reproduce-the-qemu-test) connects with the TypeScript MCP SDK. The CLI commands are setup examples. No desktop settings are needed for the tests.

**Claude Code.** The [MCP configuration guide](https://code.claude.com/docs/en/mcp) covers HTTP servers, header values and environment expansion. For [custom CA trust](https://code.claude.com/docs/en/network-config) set `NODE_EXTRA_CA_CERTS` before launching the client. Supply `SPROUT_TOKEN` via a private prompt or password manager in that same environment. In a trusted project's `.mcp.json`, merge the `sprout` entry with any existing `mcpServers`. The environment reference keeps the token out of the JSON file. Review the trust of the project and tools before enabling them.

```json
{
  "mcpServers": {
    "sprout": {
      "type": "http",
      "url": "https://pink-mac.home.arpa:19862/mcp",
      "headers": { "Authorization": "Bearer ${SPROUT_TOKEN}" }
    }
  }
}
```

**Codex CLI.** The [MCP configuration reference](https://developers.openai.com/codex/mcp/) documents `bearer_token_env_var`. The [Codex HTTP client source](https://github.com/openai/codex/blob/main/codex-rs/http-client/src/custom_ca.rs) supports `CODEX_CA_CERTIFICATE` for PEM trust. Check that the installed version's MCP transport honors the variable before relying on this example. If certificate validation fails, stop and check the name, CA and client support. Avoid disabling validation.

```sh
# macOS / Linux example, for a future local client shell
export NODE_EXTRA_CA_CERTS="$PWD/Sprout.pem"   # Claude Code or Node
export CODEX_CA_CERTIFICATE="$PWD/Sprout.pem"  # Codex
# Load SPROUT_TOKEN privately first. This command registers a server.
codex mcp add sprout --url https://pink-mac.home.arpa:19862/mcp --bearer-token-env-var SPROUT_TOKEN
```

```powershell
# Windows PowerShell environment for the chosen client
$env:NODE_EXTRA_CA_CERTS = (Resolve-Path .\Sprout.pem).Path
$env:CODEX_CA_CERTIFICATE = (Resolve-Path .\Sprout.pem).Path
```

The optional one-shot diagnostic client supports four explicit modes. For example, run `node tools/sprout.mjs check 192.168.1.42 http` for a new installation. Replace the IP and final argument to match the Mac. Select `http-bearer`, `https` or `https-bearer` as appropriate. Supply `SPROUT_CA_FILE` for HTTPS and `SPROUT_TOKEN` privately for bearer mode. For a custom port prefix the command with `SPROUT_PORT=60443` (substitute the saved port). Outside QEMU the default mode is `https-bearer`. The client never retries under a different security policy.

### DHCP and local scope

While connected, call [`get_network_info`](native-extensions.md#network-information) with `{}` to see the active IPv4 address, MAC address, router, primary DNS and DHCP status. The call reads local settings. Use `ping` to verify that the MCP server is responding.

The app uses [Open Transport interface settings](https://dev.os9.ca/techpubs/mac/OpenTransport/OpenTransport-140.html) to bind one [private IPv4](https://www.rfc-editor.org/rfc/rfc1918#section-3) address on the selected TCP port (default 19862). It allows peers in the connected subnet, restricted further to the same /24. A missing or malformed netmask, public address, self, subnet broadcast or network address fails closed. The server rejects Origin headers, unexpected Host values and common proxy forwarding headers. An HTTP Host must match the bound address or the fixed server name with the exact port. Clients may omit only the standard port for the selected scheme (HTTP 80 or HTTPS 443). See the [MCP Streamable HTTP security considerations](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports). Local networks and IP filters alone do not establish client identity.

While running, Sprout checks the interface about once a second and before authorizing requests. An address change, netmask change or lookup failure stops the server. Check that you trust the new network before choosing **Start Server** locally. If the address was temporarily unavailable when Sprout stopped, open Preferences to read the new address. The status URL updates on Start. Update an HTTP client’s IP URL or update the HTTPS name in private DNS or the client’s hosts file. The certificate and token can stay the same. Sprout uses a single fixed DNS name. It cannot distinguish trusted devices from other machines on the same LAN, or reliably identify a forwarding device that rewrites source addresses. Never forward this port.

## Storage and recovery

* `System Folder:Preferences:MCP TLS Server` stores the connection settings, startup choice, private key, certificates and any saved bearer token **in clear on the local disk**. Keep it private. Do not clone this file or restore an old copy. Sprout checks the file for corruption before use.
* Certificates last 365 days. To renew, stop the server, open Preferences, choose **Replace Keys…** and click **OK**. **Cancel** keeps the current certificate. Move any previous Desktop export aside, export the new public CA and [verify the new fingerprint](#client-trust) on each client before replacing its trust settings.
* If the profile was exposed, replace the certificate and token. If only the token was exposed, select **New Token** and click **OK**.
* Error -202 indicates a storage, integrity or save problem. Check the local Preferences folder and available space. For an invalid clock (-204), an expired certificate (-206) or one that is not yet valid (-207), correct Date & Time and time zone on the Mac and choose **Retry Clock** in Preferences. An expired certificate can be replaced there while the listener stays stopped. An invalid chain (-205) requires checking the saved identity. Verification remains mandatory and the app never falls back to HTTP. A connection failure can also mean the server is stopped, the subnet differs, the port is busy or the client doesn't support the required TLS settings. Five rejected credentials in quick succession trigger a three-second pause. HTTP 401 in token mode requires a valid bearer and HTTP 429 calls for waiting before retrying.

## Reproduce the QEMU test

Run the [native build and host checks](../README.md#build-from-source) first. The UI suite uses Node 22, QEMU with `qemu-system-ppc` and `qemu-img`, jq, hfsutils and a local OpenSSL development installation. Set `OPENSSL_PREFIX` if the OpenSSL prefix differs from `/opt/homebrew/opt/openssl`. These are host test tools.

Use a powered-off, self-contained copy of a bootable Mac OS 9.2.1 disk that you are authorized to use. The tests assume an English guest with a writable boot disk named **Untitled**, Finder 9.2, the AppleScript extension and SimpleText installed, default desktop and window positions, no existing launch alias, no live credentials and no `MCPLab42` test folder. The tests write disposable files, clear the guest log and change the guest Clipboard and preferences. Do not use a personal working image. For example, to create a fresh standalone clone from a known qcow2 image, provide its absolute path as `SOURCE_DISK` and run the following once.

```sh
test ! -e scratch/os9.qcow2 &&
  qemu-img convert -f qcow2 -O qcow2 "$SOURCE_DISK" scratch/os9.qcow2 &&
  chmod 400 scratch/os9.qcow2
```

### Single-boot smoke test

In the first terminal, start the [QEMU guest](../tools/classic-qemu.sh) and leave it running. The launcher checks that the disk is read-only and self-contained. It boots a disposable snapshot with the application on a virtual CD. The test uses a local QMP socket and forwards port 19862 on loopback only. It has no host shares.

```sh
tools/classic-qemu.sh 2
```

In a second terminal, inspect the guest.

```sh
export NATIVE_CLASSIC=1
node tools/native-qmp.mjs status screen
```

Check `scratch/classic/check.png`. If Disk First Aid has completed, run `node tools/native-qmp.mjs return`. Wait for Finder to finish opening before running the following commands. Keep the default window positions. Keep bearer tokens hidden in screenshots.

```sh
export CLASSIC_MCP_LAB_MODE=http
node tools/native-qmp.mjs close-windows select-cd open select-sprout open wait-stopped
node tools/classic-boundary.mjs closed
node tools/native-qmp.mjs toggle-server wait-running
node tools/classic-sdk.mjs
node tools/classic-boundary.mjs live
node tools/classic-ui-test.mjs --workflow
node tools/native-qmp.mjs status-window quit-app
node tools/classic-boundary.mjs closed
node tools/native-qmp.mjs power-key return
```

To test Request Detail, substitute `node tools/classic-log-test.mjs --json` for the `--workflow` line. This clears the disposable guest log, checks selection, Copy All and scrolling, and saves two window captures in `scratch/classic/json-example.png` and `scratch/classic/json-detail.png`. Run the same command without `--json` to test all 24 pages of a maximum-size request and retention across relaunch.

To focus on inventory, substitute `node tools/classic-ui-test.mjs --inventory` for the `--workflow` line. The script also runs the baseline UI checks and needs an English guest with the stock TCP/IP panel, AppleScript, Standard Additions, Geneva and Hoefler Text. It runs only through the disposable lab profile.

### Test update checks

This test contacts GitHub. Run `SPROUT_UPDATE_LAB=ON tools/classic-build.sh` and then `tools/classic-qemu.sh updates`. The restricted guest has two outbound test routes through QEMU and macOS netcat, to `api.github.com` and `release-assets.githubusercontent.com` on port 443. The Mac handles TLS, hostname checks and HTTP. The lab substitutes fixed addresses for DNS. Normal builds use Open Transport DNS directly.

From the fresh Finder desktop, run `tools/classic-suite.sh updates` in the second terminal. This checks the default, opt-out, Cancel, relaunch, Copy Link, the live release and MCP responsiveness. Add the current release version (without `v`) and the MacBinary’s 64-character SHA-256 to test the status link, Save, cancellation, full readback and duplicate filename protection. The status link appears when GitHub offers a newer release. Use a fresh guest for each run. Look for `guest-status.png` and `guest-update-window.png` in `scratch/classic/`. Rebuild without the lab flag before packaging.

### Test the icon picker

Start a fresh `tools/classic-qemu.sh 2` guest. Wait for Finder and the MCP TLS CD to finish loading. In the second terminal run `NATIVE_CLASSIC=1 CLASSIC_MCP_LAB_MODE=http tools/classic-suite.sh appearance` with `ICON_PYTHON` set to a Python with Pillow. The test checks the read-only CD, installs a writable copy in the guest, exercises Cancel, save and restore, checks live changes and bearer authentication across relaunch, compares the six Finder resources, verifies the previews, About, Finder and the Application menu across relaunches, then shuts down the guest.

### Test a blocking GameBox alert

This optional regression uses GameBox Classic 1.1.0, an English Mac OS 9.2.1 guest at 1024 × 768 in Millions of Colors, and a disposable application. No third-party program or disk image is included. Use a private, standalone test image with GameBox already installed, or put a two-fork copy on the disposable guest using `upload_file`. Use the restricted single-boot lab above. Keep QEMU's host forwarding on loopback.

1. Set up a new GameBox profile named `Lab`. Add a disposable application named `Jelly` with creator code `????`. One way to make the fixture is to copy an unconfigured test application onto a temporary HFS image, then use `hattrib -c '????' :Jelly` on the copy. Preserve both forks. Never use a real game or personal application.
2. Select Jelly as the only title. Keep the default GameBox window at (256,109) and leave the mouse alone. The test checks the window and samples the label before clicking Play. It checks the rendered prompt before clicking No and checks the cancellation message before sending Return.
3. In the same environment as the single-boot test, run the following commands. Match `CLASSIC_MCP_LAB_MODE` to the server. The first uses the MCP SDK for all input and screenshots. The second opens the prompt locally with a QMP click during an idle connection, then uses MCP for the entire recovery.

```sh
node tools/classic-gamebox-test.mjs
node tools/classic-gamebox-test.mjs --idle
```

The test uses RGB checksums of fixed English labels, so a different theme, font or window position can invalidate it. To verify the default button separately, use only a disposable fixture. Return on the first prompt applies an identifier to the file and can launch it. The automated test always declines.

### Exercise HTTPS recovery

Use a fresh `tools/classic-qemu.sh clock` run. The overlay boots with three emulated dates. No host clock setting changes. In a second terminal use `export NATIVE_CLASSIC=1 CLASSIC_MCP_LAB_MODE=http CLASSIC_MCP_PORT=19862` and `q() { node tools/native-qmp.mjs "$@"; }`. Wait for the Finder on each boot. On the first boot dismiss the completed disk check if present. Inspect `scratch/classic/check.png` after each screen command.

1. In 2024, run `q close-windows select-cd open select-sprout open wait-stopped preferences toggle-https close-preferences preferences screen`. Confirm expiry in 2025. Use `q cancel-preferences status-window quit-app power-key return` to reboot.
2. In 2015, run `q close-windows select-cd open select-sprout open toggle-server preferences export-certificate screen`. Expect an invalid clock and a disabled server. Check `node tools/classic-boundary.mjs closed`, then reboot the same way.
3. With the current clock, repeat the launch and closed check. Expect expiry. Run `q replace-certificate cancel-preferences toggle-server preferences screen` and verify cancellation restored the old expiry and the listener is still closed.
4. Run `q replace-certificate close-preferences status-window quit-app select-sprout open preferences export-certificate screen`. The relaunched app must show a new expiration and fingerprint and remain stopped. Run `tools/classic-suite.sh clock-trust FINGERPRINT` using the 64 digits from that display. This checks the public root, requests the tool list over verified HTTPS, checks the exported certificate, and shuts the lab down.

### Test a live eject and remount

Use a separate boot with `tools/classic-qemu.sh volume` in terminal 1. This attaches a second, disposable read-only HFS CD called **Volume Fixture**. Use the same clean Finder desktop as above, with no other items starting with “Volume”. For all four modes, start with Finder ready in terminal 2 and use the two commands below. Wait for the first command to finish. Read the public fingerprint from the two lines in `scratch/classic/check.png`. Set `FP` to all 64 hexadecimal digits in order. The [certificate checker](../tests/classic_public_ca.c) verifies the public root against that fingerprint before sending MCP requests. The second phase shuts the guest down.

```sh
tools/classic-suite.sh volume
# Set FP to this guest's 64 hex digits after checking its public fingerprint.
tools/classic-suite.sh volume-trust "$FP"
```

The [test](../tools/classic-volume-test.mjs) starts each MCP wait before driving Finder's Put Away command or closing the emulated CD tray. It verifies both transitions against `get_volumes`, then checks that stopping locally interrupts a pending wait and the server can start again. The test uses one loopback forward and the scratch boot disk. Each mode also runs the usual SDK, security and full tool workflow checks.

For a quick default-HTTP run, use the single-boot smoke commands above with `tools/classic-qemu.sh volume` in terminal 1. In terminal 2, substitute `node tools/classic-volume-test.mjs` for `node tools/classic-ui-test.mjs --workflow`.

## Verification

[Sprout-0.5.6.bin](https://github.com/georgebohnisch/sprout/releases/download/v0.5.6/Sprout-0.5.6.bin) is 890,240 bytes. Its SHA-256 is `41f0c6c9c06f372891de74cca5503518abc3cf39e1e4f261561053fe86bdbfeb`.

All 57 tools passed over HTTP in Mac OS 9.2.1 under QEMU, including application switching, modal dialogs and multi-part transfers with both MacBinary forks. The [Appearance test](#test-the-icon-picker) checked all 14 previews, Finder, About and the Application menu, including restoring Classic after a relaunch.
