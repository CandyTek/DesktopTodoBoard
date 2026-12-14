[English](README.md) | **简体中文**

# DesktopTodoBoard · 桌面待办

Windows 10 / 11 x64 的独立桌面清单。双击 `DesktopTodoBoard.exe` 启动，按 Win+D 回到桌面查看。普通窗口会盖住面板。面板没有任务栏按钮，托盘里的薄荷色勾选图标可以显示、隐藏或退出。

在 [GitHub Releases](https://github.com/CandyTek/DesktopTodoBoard/releases) 下载文件名以 `-windows-x64.zip` 结尾的压缩包，解压后即可运行。

![桌面待办示例，使用虚构数据](preview.png)

## 从 Rainmeter 迁移

首次运行且本地没有 `board.md` 时，程序从当前用户的“文档”目录下的 `Rainmeter\Skins\rainmeter-todo\todo\` 读取 `tasks.txt` 和 `trash.txt`。支持 UTF-8 和 GBK，保留文本、顺序和完成状态。旧皮肤的重复、重要标记及刷新脚本不参与迁移。找不到旧文件时以空清单启动。

这是一次性导入，原文件保持不变。旧皮肤可在 Rainmeter 管理界面中单独卸载，以免两个面板重叠。以后直接使用新程序，无需 Rainmeter、浏览器、网络或管理员权限。

## 工作区与任务分区

点击面板底部的工作区名称，可以选择、新建、重命名或删除工作区。左右箭头循环切换，也可按 Ctrl+Tab 或 Ctrl+Shift+Tab。重启后会回到上次使用的工作区。每个工作区有独立的清单、进度和回收站。右键任务选择「移动到工作区」即可转移任务。删除工作区需要确认，会同时删除其中的待办和回收站记录，最后一个工作区不能删除。

清单从上到下依次为「置顶」「进行中」「未规划」「已完成」。点击分区标题即可折叠或展开，折叠时仍显示任务数。默认仅折叠「已完成」。各工作区共用折叠设置，重启后保留。空分区自动隐藏。

新任务归入「进行中」。右键未完成的任务选择「置顶任务」，取消置顶时回到原分区。未置顶的任务可通过右键菜单或 Ctrl+P 在「进行中」和「未规划」之间切换。勾选任务后移入「已完成」，取消勾选时恢复之前的分区和置顶状态。

## 快速添加

右键面板或托盘图标，选择「快速添加快捷键…」。全局快捷键默认关闭且为空。勾选「启用全局快捷键」，点击输入框，按下包含 Ctrl 或 Alt 的组合键，或使用功能键（F12 除外），再点「确定」。若快捷键被占用，换一个组合键即可。取消勾选会保留按键设置，「清空」则会同时停用并清除按键。

按下快捷键后，在小窗中输入待办，按 Enter 或离开输入框保存，Shift+Enter 换行，Esc 取消。空白内容不会保存。新任务写入当前工作区的「进行中」，保持面板的显示或隐藏状态和各分区的折叠状态。保存或取消后，程序会尝试把焦点交还给原窗口。

外部程序也可以运行 `DesktopTodoBoard.exe --quick-add`，无需启用快捷键。若程序尚未启动，会隐藏主面板，仅显示输入框并驻留托盘。首次启动时可用 `DesktopTodoBoard.exe --quick-add --data "D:\Todo"` 指定数据目录。已有实例时使用该实例的工作区。

也可向已运行实例发送 Windows 消息 `WM_APP + 4`（`0x8004`），两个参数均为零。后台程序直接发消息时，Windows 有时只显示小窗，需要点一下才能输入。前台调用方可按下例先授权切换焦点。正在编辑普通待办、拖动面板或打开菜单和设置对话框时，请先结束当前操作。

```cpp
if (HWND board = FindWindowW(L"DesktopTodoBoard.Main", nullptr)) {
    DWORD pid{};
    GetWindowThreadProcessId(board, &pid);
    AllowSetForegroundWindow(pid);
    PostMessageW(board, WM_APP + 4, 0, 0);
}
```

## 操作

右键面板或托盘图标，打开「待办设置」。默认关闭「显示上下箭头」「显示编辑按钮」，开启「删除前二次确认」。删除确认适用于垃圾桶、右键菜单和 Delete 键，默认选择「否」。

| 操作 | 方法 |
| --- | --- |
| 添加 | 点击左下角的「添加待办」，或在面板上按 Ctrl+N |
| 编辑 | 双击任务文字，或选中后按 Enter / F2。Shift+Enter 在同一条内换行，回车或离开输入框保存，Esc 取消 |
| 勾选 | 点击左侧方框，或选中后按空格 |
| 排序 | 在同一分区内拖动文字，或选中后按 Ctrl+↑ / ↓。拖至列表边缘可自动滚动 |
| 删除与恢复 | 点行尾垃圾桶或按 Delete。右下角回转箭头或 Ctrl+Z 恢复最近删除的一项，保留最近 20 项 |
| 折叠 | 点击分区标题，或在右键菜单选择「折叠已完成」或「展开已完成」 |
| 位置与大小 | 拖动标题或底部空白移动，拖右下角斜线改变宽度和最大显示行数。超出时用滚轮浏览 |
| 外观 | Ctrl+滚轮缩放文字。右键可打开主题设置、锁定位置或开启精简模式隐藏标题栏 |
| 重新读取 | 在面板上按 F5，或运行 `DesktopTodoBoard.exe --reload`。编辑和拖动期间请先完成操作 |

除全局快速添加外，面板快捷键只在面板获得焦点时生效。按 ↑ / ↓ 选择任务，Esc 清除选择。托盘右键菜单里的「恢复默认布局」可以找回移出屏幕的面板，并恢复默认折叠状态。

## 设置

右键面板或托盘图标，或点击面板右上角的「…」。

- **开机自启动** 默认关闭。勾选后，程序在当前用户的 Windows 启动文件夹中创建 `DesktopTodoBoard.lnk`，下次登录时自动运行。使用 `--data` 指定的目录也会保留。取消勾选会移除快捷方式。移动程序前请先关闭自启动，在新位置重新开启。
- **主题设置** 点击色块选择背景颜色、字体颜色或主题色。拖动滑块调节背景透明度（0–100%）和文字大小（14–36）。窗口和面板会实时预览，点击「确定」保存，按 Esc 取消。「恢复默认主题」可单独重置外观。透明度为 100% 时保留极淡的背景，以便鼠标仍能点击和拖动面板。
- **语言 / Language** 可选跟随系统、简体中文、繁體中文或 English，切换后立即生效。默认跟随 Windows 显示语言，非中文系统使用英文。待办内容保持原样。
- **关于** 查看应用信息和开源许可。「前往官网 (GitHub)」会用默认浏览器打开 [DesktopTodoBoard 项目页](https://github.com/CandyTek/DesktopTodoBoard)。

## 数据和备份

右键面板或托盘图标，选择「打开数据文件夹」，即可进入当前使用的目录。默认目录为 `%LOCALAPPDATA%\DesktopTodoBoard\`，包含 UTF-8 格式的 `board.md`、上一版 `board.md.bak` 和保存布局、折叠状态、快捷键、主题及语言偏好的 `settings.ini`。保存清单时先写临时文件，再替换原文件。发现外部修改时会拒绝覆盖。若要还原备份，先退出程序，另存当前文件后将备份复制为 `board.md`。

旧版 `# Todo` 清单和回收站自动归入默认工作区，原有未完成项归入进行中。首次保存时写入新格式。旧版程序无法读取新格式，如需回退，请提前另存旧版清单。

外部程序可以直接编辑 UTF-8 文件并触发重新读取。每个工作区以 `# Workspace: 名称` 开头，名称不可为空或重复。`-` 表示进行中，`*` 表示未规划，`+` 和 `+*` 分别表示从进行中和未规划置顶的任务。勾选时只改变方括号里的标记。每条任务的续行以两个空格开头。每个工作区的 `## Trash` 之后是该区的回收站记录，按删除时间从早到晚排列。旧版程序无法读取含置顶标记的文件。

```markdown
# Workspace: 工作
+ [ ] 确认发版时间
- [x] 发送会议纪要
* [ ] 研究下季度选题
- [ ] 整理本周计划
  周五前提交

## Trash
- [ ] 先前删除的任务

# Workspace: 个人
- [ ] 买菜

## Trash
```

同一登录会话只运行一个实例。退出已有实例后，可以执行 `DesktopTodoBoard.exe --data "D:\Todo"` 使用自定义数据目录，该模式不会自动导入旧皮肤。

## 从源码构建

使用 Visual Studio 2022 的「使用 C++ 的桌面开发」工作负载，包含 Windows SDK、CMake 和 Ninja。在 PowerShell 中运行以下命令。

```powershell
.\build.cmd
.\dist\DesktopTodoBoard.exe
```

脚本生成 x64 Release 程序，执行 CTest，并将程序、说明和许可放进 `dist`。发布文件更新前请先退出正在运行的同路径程序。测试使用临时目录。在仓库根目录执行 `.\build\Release\BoardTests.exe --preview` 可用示例任务重新绘制预览，`--check-import` 可只读检查当前用户的旧清单。

## 手动发布 Windows 版本

打开 [Actions → 发布 Windows 版本](https://github.com/CandyTek/DesktopTodoBoard/actions/workflows/windows-release.yml)，点击 **Run workflow**，保留 `main` 分支，再点击 **Run workflow** 确认。

版本号留空时自动生成 `v年.月.工作流运行序号`（按 UTC 计算），也可填写 `v1.0.0` 或 `1.0.0`。已有标签不会被覆盖。构建和测试通过后，工作流会将 `dist` 打成 ZIP，连同 SHA-256 校验文件一起发布到 GitHub Releases，并标记为最新版本。普通推送和拉取请求不会发布版本。

## 实现与许可

DesktopTodoBoard 沿用 MIT 许可。面板获得焦点时按 F1，或右键面板或托盘图标选择「开源许可…」可离线查看 LightSticker 和 DeskNote 的来源、版权声明与完整许可。两份许可均嵌入 EXE。

- 基于 [JasperZhang320/LightSticker](https://github.com/JasperZhang320/LightSticker/tree/1b6b7208ef8478366ea6e08d1baca212504d2b14) 改造，保留 MIT 许可，见 [LICENSE](LICENSE)。将多便签窗口改为单清单，并重写绘制、输入、排序和持久化。
- 桌面归属与置底逻辑参考 [yophon/DeskNote](https://github.com/yophon/desknote/blob/647a4730e6b30117e9f73bb4dc4e14e0a2e33332/src/win/window_win.cpp)，见 [LICENSE-DeskNote](LICENSE-DeskNote)。用 Progman 作为窗口所有者，限制 Z 顺序。Explorer 重建时尝试重新挂接。第三方桌面外壳或拒绝最小化的窗口可能遮挡面板。
- C++17、Win32、GDI+ 和原生 EDIT 输入框，静态链接 MSVC 运行库。逐像素透明绘制，空闲时阻塞等待消息。仅挂接桌面失败时重试，长列表拖动时临时启用滚动计时器。
