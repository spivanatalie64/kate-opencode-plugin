# kate-opencode-plugin

A KTextEditor plugin that puts OpenCode inside Kate: a tool view listing the
OpenCode sessions for the directory of the document you are looking at, a
prompt box, and the reply, without leaving the editor.

## Why

Kate can shell out to arbitrary tools through External Tools, but that is not
the same as being able to *use* OpenCode while you edit — there is no tie
between the buffer on screen and the session working on it. Kate ships no
agent/ACP plugin of its own, so this adds one.

## What it does

- Connects to the shared OpenCode background service automatically, using the
  same registration the `opencode` CLI reads:
  `$XDG_STATE_HOME/opencode/service.json` for `url` and `password`, falling
  back to `$XDG_CONFIG_HOME/opencode/service.json` for the password.
- Authenticates with `Authorization: Basic base64("opencode:<password>")`,
  which is the only scheme the service accepts.
- Lists sessions whose `directory` matches the active document's directory,
  creates a new session, sends a prompt, and prints the reply.
- Says plainly in the tool view when the service is unreachable instead of
  failing silently.

## Requirements

- Kate / KTextEditor 6.x (built and verified against kate 26.08.3,
  ktexteditor 6.32.0)
- Qt 6 (Gui, Widgets, Network)
- KF6 TextEditor, CoreAddons, I18n
- A running `opencode` service for it to talk to

No extra-cmake-modules: `KF6TextEditorConfig.cmake` only pulls in
`KF6Parts` and `KF6SyntaxHighlighting`, so plain CMake is enough.

## Build and install

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
sudo cmake --install build
```

`sudo` is needed because the plugin lands in the system Qt plugin directory
(`/usr/lib/qt6/plugins/kf6/ktexteditor/kateopencodeplugin.so`). That directory
is chosen by the `KTE_PLUGIN_INSTALL_DIR` cache variable — override it if your
distribution puts Qt plugins elsewhere.

Then enable it in Kate: **Settings → Plugins → OpenCode → Enable**, and the
**OpenCode** tool view appears in the bottom sidebar.

## Packaging

Arch, deb and rpm recipes live in [`packaging/`](packaging/) and all three build
from one source tarball:

```sh
packaging/build-all.sh
```

| format | artifact |
|---|---|
| Arch | `kate-opencode-plugin-0.1.0-1-x86_64.pkg.tar.zst` |
| Debian | `kate-opencode-plugin_0.1.0-1_amd64.deb` |
| RPM | `kate-opencode-plugin-0.1.0-1.fc45.x86_64.rpm` |

Each recipe installs to the directory Kate scans on that distribution
(`/usr/lib/qt6/plugins/kf6/ktexteditor/` on Arch,
`/usr/lib/x86_64-linux-gnu/qt6/plugins/kf6/ktexteditor/` on Debian,
`/usr/lib64/qt6/plugins/kf6/ktexteditor/` on Fedora), and each derives its
dependencies from the built binary's own `DT_NEEDED` rather than from a typed-in
list. The deb and rpm are built *on* their target distro in a container, not
cross-built on Arch — see [`packaging/README.md`](packaging/README.md) for why
(a cross-built binary asks for Qt 6.12 symbol versions the target distros do
not provide).

## Sending a prompt

Type in the box and press **Send** (or `Ctrl+Return`). With no session selected
the first prompt creates one in the active document's directory; after that the
selected session in the list is reused. **New session** starts one explicitly
without a prompt. **Refresh** re-reads the service and the session list.

## Scope of this version

- Replies are polled, not streamed: `POST /api/session/{id}/prompt` answers
  with the queued inbox item, so the plugin polls
  `GET /api/session/{id}/message` for the first assistant message written
  after the prompt was accepted (ceiling ~2.5 minutes, then it reports a
  timeout).
- Agent edits are **not** written back into the Kate buffer. Read the reply and
  apply changes yourself.
- ACP (`opencode acp`) is not used; it is for editors that speak the protocol
  natively.
- The session list follows `KTextEditor::MainWindow::viewChanged`; switching
  tabs inside one view does not re-query until you press Refresh.

## Verification performed

- Built clean with cmake 4.5.1 / g++ 16.2.1 / qt6-base 6.12.1.
- A `QPluginLoader` harness confirmed the embedded metadata
  (`IID org.kde.KPluginFactory`, `Id kateopencodeplugin`, name, license) and
  that `KPluginFactory::create<KTextEditor::Plugin>()` constructs the plugin.
- Kate itself, run offscreen with `QT_PLUGIN_PATH` pointing at the built `.so`
  and an isolated `XDG_CONFIG_HOME`/`XDG_DATA_HOME`: it listed
  `kateopencodeplugin` under `[Kate Plugins]`, and with the plugin enabled it
  created the tool view (`Kate-MDI-ToolView-kateopencodeplugin-*` keys in the
  session file) with an empty error log.
- The client code, compiled from `src/opencodeclient.cpp` unchanged, listed 50
  sessions from the live shared service at `http://127.0.0.1:49374`.
- Against a local mock of the API: create session → prompt → two polls →
  `reply ... PONG`, and with a deliberately wrong password the same server
  returns 401 which the client reports as unreachable.

Not verified: a prompt against the live service (that would start a real agent
run in your project directory), and installing the Arch package or the rpm on
*this* host — both need root, which is not passwordless here. The `.deb` and
the rpm were installed into `debian:trixie-slim` and `fedora:latest` containers
instead, each with kate, where Kate discovered the plugin, constructed it when
enabled, and created the tool view with an empty error log; see
[`packaging/README.md`](packaging/README.md).

## License

GPL-2.0-or-later, see [LICENSE](LICENSE).
