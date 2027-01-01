<h1 align="center">
  <img src="docs/app-icon.png" width="62" height="62" align="absmiddle" alt="">
  桌面待办
</h1>

<p align="center">
  <strong>电脑上写下，手机上勾掉。</strong><br>
  清单保存在本机，离线就能用。需要跨设备时，再连上自己的 WebDAV。
</p>

<p align="center">
  <a href="https://github.com/CandyTek/DesktopTodoBoard/releases/download/v1.2.2/DesktopTodoBoard-v1.2.2-windows-x64.zip"><img src="docs/download-windows.svg" width="196" alt="下载 Windows x64 便携版 ZIP"></a>
  &nbsp;
  <a href="https://github.com/CandyTek/DesktopTodoBoard/releases/latest/download/desktoptodoboard.apk"><img src="docs/download-android.svg" width="196" alt="下载 Android 通用 APK"></a>
</p>

<p align="center">
  <a href="README.md">English</a> &nbsp;·&nbsp;
  <a href="https://github.com/CandyTek/DesktopTodoBoard/releases/latest">最新版本</a> &nbsp;·&nbsp;
  <a href="docs/guide_zh.md">使用指南</a> &nbsp;·&nbsp;
  <a href="docs/guide_zh.md#webdav-同步">配置同步</a>
</p>

![同一份春季发布清单在 Windows 桌面面板和 Android 手机上的显示效果。六项任务已完成三项。](docs/board-zh.png)

## 记下第一件事

**Windows 10 / 11 · x64**<br>
下载 [Windows 便携版](https://github.com/CandyTek/DesktopTodoBoard/releases/download/v1.2.2/DesktopTodoBoard-v1.2.2-windows-x64.zip)，解压后双击 `DesktopTodoBoard.exe`。点「添加待办」，输入内容，按 <kbd>Enter</kbd> 保存。清单默认贴在桌面上，按 <kbd>Win</kbd> + <kbd>D</kbd> 就能看到。

**Android 8.0 及以上 · 手机和平板**<br>
安装 [Android 通用 APK](https://github.com/CandyTek/DesktopTodoBoard/releases/latest/download/desktoptodoboard.apk)，打开「桌面待办」，点「添加待办」就能开始记录。想接着用电脑上的清单，可以[先在电脑上同步一次](docs/guide_zh.md#webdav-同步)，再点手机顶部的云朵图标。

## 工作时，随时看一眼清单

| 想做什么 | 在 Windows 上这样用 |
| --- | --- |
| 开会时核对议程 | 按 <kbd>Ctrl</kbd> + <kbd>Alt</kbd> + <kbd>T</kbd> 临时置顶，再按一次恢复原来的显示状态。 |
| 写文档时记下灵感 | 设置[快速添加快捷键](docs/guide_zh.md#快速添加)，呼出输入框，写完按 <kbd>Enter</kbd> 就能接着工作。 |
| 给小屏幕腾出空间 | 开启「贴边模式（移开自动隐藏）」，把面板拖到屏幕边缘。鼠标移到边缘就能唤出清单。 |
| 下班后切到购物清单 | 给工作和生活各建一个[工作区](docs/guide_zh.md#工作区与任务分区)，按 <kbd>Ctrl</kbd> + <kbd>Tab</kbd> 切换。 |

## 手机桌面上，你想看到什么？

<img src="docs/widgets.png" width="202" align="right" alt="Android 清单看板、专注卡片、进度圆环与快速记录控件">

点安卓版顶部的四格图标，挑一个控件，选择「添加到桌面」。

**清单看板**　逛超市时，拿到一件就勾掉一件，无需打开应用。

**专注卡片**　只看眼前的一件事。优先显示置顶任务，做完点「完成」。

**进度圆环**　看一个项目还剩多少，或汇总所有工作区的进度。

**快速记录**　临时想到一件事，点一下就能写，保存后回到手机桌面。

每个控件都能跟随当前清单，也能固定到指定工作区。[查看控件尺寸和操作](docs/guide_zh.md#android-手机与平板)

<br clear="both">

## 清单存在哪里？

Windows 把待办保存在本机可读的 `board.json` 文件里。Android 可以导入、导出 JSON 备份。两端都能独立使用，断网也能照常记录。

开启 **WebDAV** 后，设备之间增量同步。两端同时修改同一条待办的正文时，应用会保留两个版本，方便你核对。同步文件在服务端可读，请使用私有的 HTTPS 目录。

[连接多台设备](docs/guide_zh.md#webdav-同步) · [备份与恢复](docs/guide_zh.md#数据和备份) · [同步协议](docs/sync.md)

## 关于项目

[从源码构建](docs/guide_zh.md#从源码构建) · [版本记录与校验文件](https://github.com/CandyTek/DesktopTodoBoard/releases) · [反馈问题](https://github.com/CandyTek/DesktopTodoBoard/issues)

DesktopTodoBoard 采用 [MIT 许可](LICENSE)，基于 [LightSticker](https://github.com/JasperZhang320/LightSticker) 开发，桌面窗口处理参考了 [DeskNote](https://github.com/yophon/DeskNote)。[查看致谢与第三方许可](docs/guide_zh.md#实现与许可)
