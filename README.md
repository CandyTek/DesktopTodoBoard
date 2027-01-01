<h1 align="center">
  <img src="docs/app-icon.png" width="62" height="62" align="absmiddle" alt="">
  DesktopTodoBoard
</h1>

<p align="center">
  <strong>Write it down on your desktop. Check it off on your phone.</strong><br>
  Works offline without an account. Sync across devices with your own WebDAV server.
</p>

<p align="center">
  <a href="https://github.com/CandyTek/DesktopTodoBoard/releases/download/v1.2.2/DesktopTodoBoard-v1.2.2-windows-x64.zip"><img src="docs/download-windows.svg" width="196" alt="Download the Windows x64 ZIP"></a>
  &nbsp;
  <a href="https://github.com/CandyTek/DesktopTodoBoard/releases/latest/download/desktoptodoboard.apk"><img src="docs/download-android.svg" width="196" alt="Download the universal Android APK"></a>
</p>

<p align="center">
  <a href="README_zh.md">简体中文</a> &nbsp;·&nbsp;
  <a href="https://github.com/CandyTek/DesktopTodoBoard/releases/latest">Latest release</a> &nbsp;·&nbsp;
  <a href="docs/guide.md">User guide</a> &nbsp;·&nbsp;
  <a href="docs/guide.md#webdav-sync">Set up sync</a>
</p>

![The same Spring launch list on the Windows desktop and an Android phone, with three of six tasks complete.](docs/board-en.png)

## Start with one task

**Windows 10 or 11 · x64**<br>
Extract the [portable ZIP](https://github.com/CandyTek/DesktopTodoBoard/releases/download/v1.2.2/DesktopTodoBoard-v1.2.2-windows-x64.zip) and run `DesktopTodoBoard.exe`. Click **Add task**, type a reminder and press <kbd>Enter</kbd>. The board stays behind your windows. Press <kbd>Win</kbd> + <kbd>D</kbd> to see it.

**Android 8.0 or later · phones and tablets**<br>
Install the [universal APK](https://github.com/CandyTek/DesktopTodoBoard/releases/latest/download/desktoptodoboard.apk) and open **Todo Board**. Tap **Add task** to start a list. To bring over your Windows tasks, [sync the computer first](docs/guide.md#webdav-sync), then tap the cloud on your phone.

## Keep your place while you work

| When you want to… | Try this on Windows |
| --- | --- |
| Check the plan mid-call | Press <kbd>Ctrl</kbd> + <kbd>Alt</kbd> + <kbd>T</kbd> to bring the board forward. Press it again to put it back. |
| Capture an idea while typing | Assign a [Quick add shortcut](docs/guide.md#quick-add). Type the idea and press <kbd>Enter</kbd> to return to your work. |
| Make room on a small screen | Turn on **Auto-hide at screen edges** and drag the board to an edge. Hover there to bring it back. |
| Switch from work to personal tasks | Give each list its own [workspace](docs/guide.md#workspaces-and-task-sections). Press <kbd>Ctrl</kbd> + <kbd>Tab</kbd> to switch. |

## Take the right list with you

<img src="docs/widgets-en.png" width="202" align="right" alt="Four Android widgets showing a work list, one priority, a progress ring and quick entry">

Choose **Home screen widgets** in the Android toolbar. Pick a widget and tap **Add widget**.

**Task list** lets you check off groceries without opening the app.

**Focus** puts a single pinned task on your home screen. Tap **Done** when you finish.

**Progress** shows how much is left in one workspace or across all of them.

**Quick entry** opens a small editor and returns you to your home screen after you save.

Each widget can follow the active list or stay on a workspace you choose. [See sizes and controls](docs/guide.md#android-phones-and-tablets).

<br clear="both">

## Where your tasks live

Windows keeps a readable `board.json` on your computer. Android can export and import JSON backups. Both apps work independently, including offline.

With **WebDAV** enabled, devices exchange changes. If you edit the same text in two places, both versions are kept for review. Use a private HTTPS folder. The server can read the synced files.

[Connect your devices](docs/guide.md#webdav-sync) · [Back up or restore a list](docs/guide.md#data-and-backups) · [Sync protocol](docs/sync.md)

## Project

[Build from source](docs/guide.md#building-from-source) · [Release notes and checksums](https://github.com/CandyTek/DesktopTodoBoard/releases) · [Report an issue](https://github.com/CandyTek/DesktopTodoBoard/issues)

DesktopTodoBoard is [MIT licensed](LICENSE). It builds on [LightSticker](https://github.com/JasperZhang320/LightSticker) and uses desktop window techniques from [DeskNote](https://github.com/yophon/DeskNote). See [credits and licenses](docs/guide.md#implementation-and-licensing).
