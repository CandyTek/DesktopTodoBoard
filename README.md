**English** | [简体中文](README_zh.md)

# DesktopTodoBoard

DesktopTodoBoard is an offline to-do list for 64-bit Windows 10 and 11 and Android phones and tablets. Optional WebDAV sync exchanges incremental changes between devices.

On Windows, double-click `DesktopTodoBoard.exe` to start it. The panel stays behind regular windows by default. Press Win+D to see it on your desktop or Ctrl+Alt+T to bring it to the front temporarily. It has no taskbar button. Use the mint-green check mark in the system tray to show or hide the panel or quit the app.

Download the archive ending in `-windows-x64.zip` from [GitHub Releases](https://github.com/CandyTek/DesktopTodoBoard/releases), extract it, and run the executable.

![DesktopTodoBoard with sample tasks](preview.png)

## Android phones and tablets

[Download the universal Android APK](https://github.com/CandyTek/DesktopTodoBoard/releases/latest/download/desktoptodoboard.apk) · [All releases](https://github.com/CandyTek/DesktopTodoBoard/releases)

Open **⋯ → App updates → Check for updates**. Checks are manual by default. You can enable daily or weekly checks on launch. Pre-releases and the backup index are separate opt-ins. If the GitHub API is unavailable, the backup option reads `updates.json` from the latest stable release.

When you choose to download an update, RC Android Updater verifies the size, SHA-256, package, version and signing certificate. Allow installations from Todo Board if Android prompts you, then confirm the installation. Update checks never send tasks or WebDAV credentials.

Use Android 8.0 or later. Tap the workspace name to switch lists, or use the sidebar on a wide screen. Tap text to edit it, check a circle to mark a task complete, or long press the text to drag a task within its section. The menu on each row includes pinning, reordering, moving between workspaces and deletion. The top-right menu manages workspaces, restores deleted tasks, and imports and exports JSON backups.

<p>
  <img src="docs/android.png" width="264" alt="Android task list with sample data">
  <img src="docs/widgets.png" width="264" alt="List, focus, progress and quick entry widgets">
</p>

Open the widgets gallery from the top bar and choose **Add widget**. You can also long press an empty part of the home screen and find **Todo Board** in the widget picker.

| Widget | Suggested size | Home screen actions |
| --- | --- | --- |
| Task list | 4 × 3 | Scroll, check or uncheck a task, tap the count to hide completed tasks, add items or sync |
| Focus | 4 × 2 | Cycle through tasks, edit or complete one, optionally limit the view to pinned tasks |
| Progress | 2 × 2 | Open the list, track one or all workspaces, widen the widget to see the remaining count |
| Quick entry | 4 × 1 | Open a small editor, add a regular, pinned or later task and return to where you were |

Each widget can follow the current workspace or stay on a particular list. Tap its workspace name to cycle through lists. Use **Home screen widgets → Customize** to adjust individual widgets, including background translucency. Consider who can see the home screen when choosing a workspace.

## WebDAV sync

The apps work offline. To sync, start with the device that has your main list.

1. On Windows right-click the panel or tray icon, then choose **WebDAV sync → Sync settings…**. On Android tap the cloud in the top bar.
2. Use the same dedicated HTTPS folder, account and app password on all devices. The Nutstore default is `https://dav.jianguoyun.com/dav/DesktopTodoBoard/`. Entering the Nutstore service root automatically adds `DesktopTodoBoard/`. On other services, create the parent folder first. The server must honor conditional writes and MOVE with overwrite disabled.
3. Choose **Save and sync**. With automatic sync off, use **Sync now** in the Windows submenu, the Android overflow menu or the sync screen. Changing the URL or account requires entering the password again.
4. The first sync merges workspaces, tasks and trash. Checking a task on one device and editing it on another preserves both changes. Concurrent edits to the same task text keep two copies. Workspace deletion propagates to other devices. Back up important data first.

Automatic sync batches edits for about eight seconds. Windows polls about every five minutes. Android checks on foreground use and asks JobScheduler for a 15-minute background interval. Power management can defer these jobs. The unmetered option applies to automatic sync. An explicit sync uses the current network.

ETag checks avoid downloading an unchanged index. Devices normally fetch only missing patches. Checking a box leaves task text out of the patch. Small changes to long notes can send just a replacement fragment. A snapshot holds up to 31 following patches before the next write creates a fresh snapshot. The arrows in sync status count application payload bytes, excluding HTTP headers, TLS and other network overhead. See [protocol and recovery](docs/sync.md).

Windows protects account details with DPAPI. Android uses Android Keystore. Lists travel over HTTPS and remain readable on the server. There is no end-to-end encryption. Theme, shortcuts, selected workspace and widget settings stay local. Disconnecting removes local credentials and the sync baseline while retaining local and remote lists. Let the app manage the server directory. Make manual edits in the local JSON file.

## Migrating from Rainmeter

On first launch on Windows, if both `board.json` and `board.md` are missing, DesktopTodoBoard looks for `tasks.txt` and `trash.txt` in `Rainmeter\Skins\rainmeter-todo\todo\` under your Documents folder. It reads UTF-8 and GBK files and preserves task text, order, and completion status. Recurrence rules, importance flags, and refresh scripts from the old skin are skipped. If the files are missing, the app starts with an empty list.

This one-time import leaves the original files untouched. To prevent the two panels from overlapping, unload the old skin in Rainmeter's Manage window. DesktopTodoBoard runs independently and requires no Rainmeter installation, browser, network connection, or administrator privileges.

## Workspaces and task sections

Click the workspace name at the bottom of the panel to switch, create, rename, or delete workspaces. Cycle through them with the left and right arrow buttons or Ctrl+Tab and Ctrl+Shift+Tab. The app remembers your last workspace across restarts. Each workspace has its own task list, progress, and trash. To transfer a task, right-click it and choose **Move to workspace**. Deleting a workspace requires confirmation and removes all its tasks and trash. You cannot delete the last workspace.

The sections appear in this order from top to bottom — **Pinned**, **In progress**, **Unplanned**, and **Completed**. Click a heading to collapse or expand a section. Collapsed sections still show the task count. Only **Completed** is collapsed by default. All workspaces share the same collapse settings, which persist across restarts. Empty sections are hidden automatically.

New tasks go into **In progress**. To pin an unfinished task, right-click it and choose **Pin task**. Unpinning returns it to its original section. For unpinned tasks, use the context menu or Ctrl+P to switch between **In progress** and **Unplanned**. Checking a task moves it to **Completed**. Unchecking it restores its previous section and pin status.

## Window controls

Right-click the panel or tray icon to toggle these options. All three start off and keep their settings across restarts.

- **Always on top** keeps the entire panel above regular windows. Turn it off to return an undocked panel to the desktop. The separate **Pin task** command controls task order.
- **Click-through** sends clicks, right-clicks and scrolling to the window underneath. To turn it off, right-click the check mark in the system tray and uncheck **Click-through**. You can also use the temporary pin shortcut to interact with the panel briefly.
- **Auto-hide at screen edges** lets you drag the title or empty footer space to any edge of the current display's work area. Release to dock. A panel already near an edge docks when you enable this option. The docked panel stays above other windows and slides into a thin strip when you move the pointer away. Hover in the activation area to bring it back. Drag away from the edge to undock, or uncheck the option to disable docking. Unlock the panel first if its position is locked.

Right-click and choose **Edge activation area…** to preview changes with the sliders. Click **OK** to save or press Esc to cancel. Pixel values follow the display's scaling setting.

| Setting | Default | What it controls |
| --- | --- | --- |
| Hover depth | 8 px | How far the hover area extends inward from the work area edge (1–64 px). Outside the visible strip, clicks still reach the window underneath. |
| Hover length | 100% | The centered portion of the panel edge that responds to hovering (10–100%). Reduce it to avoid triggering the panel near the ends. |
| Strip width | 2 px | The thickness of the visible strip (1–5 px). Changing this leaves the hover depth unchanged. |

**Temporary pin** uses the global shortcut Ctrl+Alt+T by default. It brings the panel forward even when hidden or collapsed and suspends click-through. Press the shortcut again, press Esc in the panel, or switch to another app to restore the previous settings and visibility. While editing, Esc cancels the edit first.

Choose **Temporary pin shortcut…** to change, disable or clear the shortcut. The menu displays the active key combination. If Quick add already uses Ctrl+Alt+T, it keeps that shortcut. Choose another combination for Temporary pin.

## Quick add

Right-click the panel or tray icon and choose **Quick add shortcut…**. The global shortcut is disabled and unassigned by default. Check **Enable global shortcut**, click the input field, and press a key combination that includes Ctrl or Alt, or a function key other than F12. Click **OK**. If the shortcut is already in use, choose another one. Unchecking the option keeps the key assignment. **Clear** disables the shortcut and removes the assignment.

Press the shortcut and type a task in the small window. Press Enter or move focus out of the field to save, Shift+Enter to insert a line break, or Esc to cancel. Blank entries are ignored. New tasks go into **In progress** in the current workspace. The panel stays visible or hidden as before, and sections keep their collapsed or expanded state. After you save or cancel, the app tries to return focus to the previous window.

Other programs can run `DesktopTodoBoard.exe --quick-add` even when the shortcut is disabled. If the app is not running, it starts in the system tray with the main panel hidden and only the input window visible. When starting the app, use `DesktopTodoBoard.exe --quick-add --data "D:\Todo"` to specify a data folder. If an instance is already running, Quick add uses its current workspace.

You can also send the Windows message `WM_APP + 4` (`0x8004`) to a running instance with both parameters set to zero. If a background process sends the message directly, Windows may show the input window without giving it focus. Click the window to start typing. A foreground caller can grant permission to take focus as shown below. Before invoking Quick add, finish editing any task or dragging the panel and close any open menus or settings dialogs.

```cpp
if (HWND board = FindWindowW(L"DesktopTodoBoard.Main", nullptr)) {
    DWORD pid{};
    GetWindowThreadProcessId(board, &pid);
    AllowSetForegroundWindow(pid);
    PostMessageW(board, WM_APP + 4, 0, 0);
}
```

## Controls

Right-click the panel or tray icon and choose **Task settings**. By default, **Show up and down arrows** and **Show edit button** are off, and **Confirm before deleting** is on. Deleting a task with the trash icon, context menu, or Delete key prompts for confirmation with **No** selected by default.

| Action | How to do it |
| --- | --- |
| Add | Click **Add task** at the bottom left or press Ctrl+N in the panel. |
| Edit | Double-click the task text or select a task and press Enter or F2. Shift+Enter inserts a line break. Press Enter or leave the field to save, or Esc to cancel. |
| Toggle completion | Click the checkbox on the left or select a task and press Space. |
| Reorder | Drag the task text within its section or select a task and press Ctrl+↑ or Ctrl+↓. Drag near the edge of the list to scroll automatically. |
| Delete and restore | Click the trash icon at the end of a row or press Delete. Click the curved arrow at the bottom right or press Ctrl+Z to restore the most recently deleted task. The trash holds the last 20 deletions. |
| Collapse or expand | Click a section heading or choose **Fold done** or **Show done** from the context menu. |
| Move and resize | Drag the title or the empty space at the bottom to move the panel. Drag the diagonal grip at the bottom right to adjust the width and maximum number of visible rows. Use the mouse wheel to scroll longer lists. |
| Change appearance | Hold Ctrl and scroll to adjust text size. Right-click to open **Theme settings**, select **Lock position and size**, or enable **Compact mode** to hide the title bar. |
| Reload | Press F5 in the panel or run `DesktopTodoBoard.exe --reload`. Finish editing or dragging first. |

Except for Temporary pin and Quick add, keyboard shortcuts work only when the panel has focus. Press ↑ or ↓ to select a task and Esc to clear the selection or end a temporary pin. If the panel moves off-screen, right-click the tray icon and choose **Reset layout**. This also restores the default section collapse settings and turns off Always on top, Click-through and Auto-hide at screen edges.

## Settings

Right-click the panel or tray icon, or click **…** at the top right of the panel.

- **Start with Windows** is off by default. Enabling it creates `DesktopTodoBoard.lnk` in your Windows Startup folder so the app runs the next time you sign in. The shortcut preserves any folder specified with `--data`. Disabling the option removes the shortcut. Before moving the app, disable this option and then re-enable it from the new location.
- **Theme settings** lets you click a swatch to choose the background, text, or accent color. Drag the sliders to adjust background transparency (0–100%) and text size (14–36). The dialog and panel preview changes as you make them. Click **OK** to save or press Esc to cancel. **Reset theme** resets only the appearance. At 100% transparency, a faint background remains so you can still click and drag the panel.
- **Language / 语言** offers **Use system language**, **简体中文**, **繁體中文**, and **English**. Changes take effect immediately and leave task text unchanged. By default, the app follows the Windows display language and uses English on systems with a non-Chinese display language.
- **About** shows app information and open-source licenses. **Project website (GitHub)** opens the [DesktopTodoBoard project page](https://github.com/CandyTek/DesktopTodoBoard) in your default browser.

## Windows updates

Right-click the panel or tray icon and choose **Check for updates…**. Under **Update frequency**, choose **Weekly** (default), **Daily**, or **Manual only**. The first automatic check runs about 20 seconds after launch if due. Checks continue while the app stays open, seven days or 24 hours after the last check. Manual mode disables automatic network checks.

Expand **Release notes** to see what changed. **Start update** downloads the package, verifies it, and restarts the app. **Skip this version** suppresses automatic reminders for that release. **Don't remind me again** switches to manual checks. Re-enable automatic checks from the same menu. Manual checks still show skipped versions.

The app checks stable GitHub Releases and accepts only the matching Windows x64 ZIP from this repository. It verifies the download size and GitHub's SHA-256 digest. No tasks or settings are sent. Installation requires Windows PowerShell and write access to the app folder. Only the executable is replaced. The app keeps its filename, custom `--data` directory, and panel visibility. You can also download a replacement from the [latest release](https://github.com/CandyTek/DesktopTodoBoard/releases/latest).

## Data and backups

On Windows right-click the panel or tray icon and choose **Open data folder**. The default location is `%LOCALAPPDATA%\DesktopTodoBoard\`.

| File | Contents |
| --- | --- |
| `board.json` | Readable UTF-8 workspaces, tasks and trash in array order |
| `board.json.bak` | Previous Windows save |
| `settings.ini` | Layout, window behavior, shortcuts, theme and language |
| `webdav.dpapi` | Connection settings protected for the current Windows user |
| `webdav.state` | Local sync baseline, including task text. Keep private |

**Upgrading from 1.1 or earlier** — Quit the old app first. If `board.json` is missing, the new version imports the existing `board.md` once. It keeps sections, order, line breaks, completion state and trash. Legacy `# Todo` lists map to the default workspace. The original file stays unchanged. Later edits go to JSON and are invisible to old versions. If a sync baseline exists but the board is missing, the app stops writing to prevent accidental replacement with an empty list.

Edit `board.json` in UTF-8 and press F5 or run `DesktopTodoBoard.exe --reload`. Use unique, nonempty workspace names. Keep existing IDs intact. New records may omit `id` and the app will assign one. Boolean fields default to false. A minimal board looks like this.

```json
{
  "version": 1,
  "workspaces": [
    {
      "name": "Work",
      "tasks": [
        { "text": "Confirm release date", "pinned": true },
        { "text": "Send meeting notes", "done": true },
        { "text": "Draft this week's plan\nSubmit by Friday", "unplanned": true }
      ],
      "trash": []
    }
  ]
}
```

Windows writes a temporary file before replacing the original. It refuses to overwrite external modifications. To restore a backup, pause automatic sync, quit the app, save a separate copy of the current list and copy the backup to `board.json`. Review the result before syncing. Android uses the system document picker. Importing a backup creates independent workspaces with numbered suffixes for duplicate names and preserves the existing data.

Only one instance runs per Windows sign-in session. To use a custom data folder, quit the running instance and run `DesktopTodoBoard.exe --data "D:\Todo"`. This mode skips the automatic import from the old Rainmeter skin.

## Building from source

### Windows

Install the **Desktop development with C++** workload in Visual Studio 2022, including the Windows SDK, CMake, and Ninja. Run these commands in PowerShell.

```powershell
.\build.cmd
.\dist\DesktopTodoBoard.exe
```

The script builds the x64 Release executable, runs CTest, and copies the executable, documentation, and licenses to `dist`. Quit any running copy of the app at that path before updating the release files. Tests use temporary folders.

From the repository root, run `.\build\Release\BoardTests.exe --preview` to regenerate the preview with sample tasks. Use `--check-import` to inspect the current user's legacy list without modifying it.

On first configuration CMake downloads and verifies pinned copies of the updater and nlohmann/json. To use a local checkout, pass `-DFETCHCONTENT_SOURCE_DIR_AUTOUPDATER=path` and `-DFETCHCONTENT_SOURCE_DIR_BOARD_JSON=path` when configuring CMake. The default version comes from `CMakeLists.txt`. The release workflow embeds the three numeric components of the tag and checks the executable's version before packaging it.

### Android

Use JDK 17 or 21 and Android SDK Platform 35. Open `android` in Android Studio or run the following in the repository root. Replace `SERIAL` with the target device from `adb devices`.

```powershell
git submodule update --init github-rc-updater-android
.\android\gradlew.bat -p android :app:assembleDebug :app:assembleDebugAndroidTest :app:lintDebug :app:checkPlatformOnly :updater:testDebugUnitTest
adb -s SERIAL install -r android\app\build\outputs\apk\debug\app-debug.apk
adb -s SERIAL install -t -r android\app\build\outputs\apk\androidTest\debug\app-debug-androidTest.apk
adb -s SERIAL shell am instrument -w com.candytek.todoboard.test/com.candytek.todoboard.DeviceChecks
```

The app uses Java 11, XML and Android platform APIs. `checkPlatformOnly` allows just the pinned native Java updater in both build variants. Neither Support nor AndroidX is loaded. Instrumentation uses sample data and an in-memory WebDAV server. Keep the signing certificate for upgrades. Uninstalling clears local tasks and widgets.

On Windows, set `JAVA_HOME` and `ANDROID_HOME`, install SDK Build Tools 35.0.0, and run `.\android\package-release.ps1 -KeyStore <path>` in PowerShell 7. The signer prompts for the password. Automated builds can supply `DTB_ANDROID_KEYSTORE` and `DTB_ANDROID_SIGNING` in the process environment. Use `-KeyAlias` to choose among multiple keys. The script checks the Gradle wrapper, tests, manifest metadata and signing certificate, then writes `desktoptodoboard.apk`, its SHA-256 file and `updates.json` to `dist/vVERSION`. Use `-Offline` with a populated dependency cache. For a separate distribution, specify your own certificate fingerprint with `-CertificateSha256` and change the update repository. Keep signing material private.

**Publishing both platforms** involves matching the CMake version and Android `versionName` and incrementing `versionCode`. Attach those three files and the matching Windows ZIP and checksum to the same tagged GitHub release. Keep the exact APK filename and case. Use a fresh CMake install directory for the ZIP to exclude previous builds and local data.

## Publishing a Windows release manually

This workflow only produces Windows assets. For a combined release, use the steps above so the latest release includes the APK and backup index.

Open [Actions → 发布 Windows 版本](https://github.com/CandyTek/DesktopTodoBoard/actions/workflows/windows-release.yml), click **Run workflow**, leave `main` selected, and click **Run workflow** again to confirm.

Leave the version blank to generate a tag in the format `vYEAR.MONTH.RUN_NUMBER` using the UTC year and month and the workflow run number. You can also enter `v1.0.0` or `1.0.0`. The workflow never overwrites an existing tag. Once the build and tests pass, it packages `dist` as a ZIP archive, publishes it with a SHA-256 checksum file on GitHub Releases, and marks the release as latest. Regular pushes and pull requests do not publish releases.

## Implementation and licensing

DesktopTodoBoard retains the MIT license. Press F1 while the panel has focus, or right-click the panel or tray icon and choose **Open-source licenses…** to view the source references, copyright notices, and full licenses for LightSticker, DeskNote, the updater and the JSON library offline. All four licenses are embedded in the executable.

- DesktopTodoBoard is based on [JasperZhang320/LightSticker](https://github.com/JasperZhang320/LightSticker/tree/1b6b7208ef8478366ea6e08d1baca212504d2b14) and retains its [MIT license](LICENSE). A single task list replaces the multiple sticky note windows. Rendering, input handling, reordering, and storage have been rewritten.
- Desktop window ownership and positioning draw on [yophon/DeskNote](https://github.com/yophon/desknote/blob/647a4730e6b30117e9f73bb4dc4e14e0a2e33332/src/win/window_win.cpp). See [LICENSE-DeskNote](LICENSE-DeskNote). In desktop mode the panel uses Progman as its owner and restricts its position in the Z order. It tries to reattach when Explorer restarts. Third-party desktop shells or windows that refuse to minimize may cover the panel.
- Android updates use [CandyTek/github-rc-updater-android](https://github.com/CandyTek/github-rc-updater-android). The APK includes the Apache 2.0 license and NOTICE in `assets/rc-updater/`.
- Windows updates use [CandyTek/github-releases-autoupdater](https://github.com/CandyTek/github-releases-autoupdater). Its MIT license is included as `LICENSE-Autoupdater` in the release archive.
- Windows JSON support uses [nlohmann/json](https://github.com/nlohmann/json). The release archive includes its MIT license as `LICENSE-json`.
- The Windows app uses C++17, Win32, GDI+, and native EDIT controls. It links the MSVC runtime statically, renders with per-pixel transparency, and waits for messages while idle. Timers handle retries after failed desktop attachment, scrolling during a drag, edge detection and animation, sync and scheduled update checks.
