[← 桌面待办](../README_zh.md) · [English](guide.md)

# 桌面待办使用指南

## Windows 桌面

从 [GitHub Releases](https://github.com/CandyTek/DesktopTodoBoard/releases/latest) 下载文件名以 `-windows-x64.zip` 结尾的压缩包。解压后双击 `DesktopTodoBoard.exe` 即可运行，支持 Windows 10 / 11 x64。

面板默认位于普通窗口下方，不占用任务栏。按 **Win+D** 回到桌面查看，或按 **Ctrl+Alt+T** 临时置顶。单击托盘里的白底绿色图标可显示或隐藏面板，右键可打开菜单或退出。

<img src="../preview.png" width="524" alt="Windows 上的春季发布工作区，六项待办已完成三项">

## Android 手机与平板

[下载 Android 通用 APK](https://github.com/CandyTek/DesktopTodoBoard/releases/latest/download/desktoptodoboard.apk) · [全部版本](https://github.com/CandyTek/DesktopTodoBoard/releases)

打开「… → 应用更新 → 检查更新」查看新版本。默认仅手动检查，也可选择在启动时每天或每周检查一次。预发布版本和备用更新清单各有独立开关，默认关闭。GitHub 接口受限时，可开启备用清单读取最新正式版附带的 `updates.json`。

点下载后，RC Android Updater 会校验文件大小、SHA-256、包名、版本和签名。首次安装更新时，按系统提示允许「桌面待办」安装应用，再确认安装。更新检查不会发送清单或 WebDAV 账户。

Android 8.0 及以上可用。手机点顶部工作区名称切换清单，宽屏设备左侧直接显示工作区。点文字编辑，勾选圆圈切换完成状态，长按文字可在同一分区内拖动排序。任务旁的「…」可以置顶、移到其他工作区、调整顺序或删除。右上角的「…」可管理工作区、恢复回收站任务、导入或导出 JSON 备份。

<p>
  <img src="android.png" width="264" alt="手机清单界面，使用虚构的发布计划">
  <img src="widgets.png" width="264" alt="清单看板、专注卡片、进度圆环、快速记录">
</p>

点右上角的四格图标，预览控件并选择「添加到桌面」。如果启动器不支持应用内添加，也可以长按桌面空白处，从小部件列表选择「桌面待办」。

| 控件 | 推荐尺寸 | 在桌面上可以做什么 |
| --- | --- | --- |
| 清单看板 | 4 × 3 | 滚动查看，点任务勾选或撤销，点计数切换已完成项的显示。还可直接新增、同步 |
| 专注卡片 | 4 × 2 | 优先显示置顶任务。切换下一项、打开编辑或直接完成。可以只看置顶 |
| 进度圆环 | 2 × 2 | 查看完成比例，点圆环打开清单。支持跨工作区统计，横向拉宽后显示剩余数量 |
| 快速记录 | 4 × 1 | 从桌面直接打开输入框，按普通、置顶或未规划保存，完成后返回原界面 |

每个控件都能跟随当前工作区，也能单独固定工作区。多个工作区时，点控件上的工作区名称可循环切换。打开应用的「桌面控件 → 调整控件」可分别设置半透明背景和显示偏好。控件会在桌面展示待办内容，请根据设备使用环境选择清单。

## WebDAV 同步

单机使用无需账号。要同步，请先在有主要清单的设备上完成首次同步，再连接其他设备。

1. Windows 右键面板或托盘图标，打开「WebDAV 同步 → 同步设置…」。Android 点顶部云朵图标。
2. 每台设备使用同一 HTTPS 专用目录、账号及应用密码。坚果云的默认目录为 `https://dav.jianguoyun.com/dav/DesktopTodoBoard/`。输入服务根地址时会自动补上 `DesktopTodoBoard/`。使用其他服务时先建好父目录，服务端须支持条件写入及禁止覆盖的 MOVE。
3. 选择「保存并同步」。关闭自动同步仍可使用「立即同步」。Windows 从右键菜单进入，手机从「…」或同步页进入。更换地址或账号需重新输入应用密码。
4. 首次连接会合并工作区、任务和回收站。不同设备分别修改内容和勾选状态时，两种修改可以合并。同一待办的正文发生冲突时会保留两份。删除工作区会传播到其他设备，操作前请先导出备份。

连续修改会集中在约 8 秒后同步。自动模式下 Windows 约每 5 分钟检查一次，Android 前台定期检查，后台通过系统 JobScheduler 安排约 15 分钟的周期任务，省电策略可能推迟执行。Android 可选「仅在非计费网络自动同步」，手动操作仍使用当前网络。

两端用 ETag 检查小索引，正常情况下只交换缺少的补丁。勾选不会重传正文，局部编辑长文本会尽量只发变化片段。一个快照最多附带 31 个补丁，下一次写入会生成新快照。同步状态中的 ↑ 和 ↓ 只统计应用数据字节，不含 HTTP 头、TLS 和重试的其他开销。详见[同步协议和恢复方法](sync.md)。

**数据范围**　账号与应用密码分别用 Windows DPAPI 和 Android Keystore 保护。清单使用 HTTPS 传输，服务端文件可读，未做端到端加密。主题、快捷键、当前工作区和控件偏好只留在本机。断开连接会移除本机凭据与同步基线，保留两端清单。云端目录只交给应用维护，手工修改请使用本机 JSON。

## 从 Rainmeter 迁移

Windows 首次运行且本地既没有 `board.json` 也没有 `board.md` 时，程序从当前用户的“文档”目录下的 `Rainmeter\Skins\rainmeter-todo\todo\` 读取 `tasks.txt` 和 `trash.txt`。支持 UTF-8 和 GBK，保留文本、顺序和完成状态。旧皮肤的重复、重要标记及刷新脚本不参与迁移。找不到旧文件时以空清单启动。

这是一次性导入，原文件保持不变。旧皮肤可在 Rainmeter 管理界面中单独卸载，以免两个面板重叠。以后直接使用新程序，无需 Rainmeter、浏览器、网络或管理员权限。

## 工作区与任务分区

点击面板底部的工作区名称，可以选择、新建、重命名或删除工作区。左右箭头循环切换，也可按 Ctrl+Tab 或 Ctrl+Shift+Tab。重启后会回到上次使用的工作区。每个工作区有独立的清单、进度和回收站。右键任务选择「移动到工作区」即可转移任务。删除工作区需要确认，会同时删除其中的待办和回收站记录，最后一个工作区不能删除。

清单从上到下依次为「置顶」「进行中」「未规划」「已完成」。点击分区标题即可折叠或展开，折叠时仍显示任务数。默认仅折叠「已完成」。各工作区共用折叠设置，重启后保留。空分区自动隐藏。

新任务归入「进行中」。右键未完成的任务选择「置顶任务」，取消置顶时回到原分区。未置顶的任务可通过右键菜单或 Ctrl+P 在「进行中」和「未规划」之间切换。勾选任务后移入「已完成」，取消勾选时恢复之前的分区和置顶状态。

## 窗口置顶、鼠标穿透与贴边

右键面板或托盘图标可以切换以下三项。它们默认关闭，重启后保留设置。

- **窗口置顶** 让整个面板保持在普通窗口上方。取消勾选后，未贴边的面板回到桌面层。任务菜单中的「置顶任务」只影响清单排序。
- **鼠标穿透** 让点击、右键和滚轮交给面板下方的窗口。要恢复操作，右键「桌面待办」托盘图标，取消勾选「鼠标穿透」。也可以用临时置顶快捷键短暂操作面板。
- **贴边模式** 开启后，拖动标题或底部空白到当前屏幕工作区的任一边缘，松手吸附。已经靠近边缘的面板会直接吸附。鼠标移开后，面板收成一条细条，在边缘感应区内悬停即可展开。贴边期间面板浮在其他窗口上方。拖离边缘可解除吸附，取消勾选则关闭贴边模式。若位置已锁定，请先解锁再拖动。

右键选择「贴边激活范围…」，拖动滑块即可预览。点击「确定」保存，按 Esc 取消。像素数会随显示器缩放比例调整。

| 设置 | 默认值 | 作用 |
| --- | --- | --- |
| 向内感应距离 | 8 px | 从工作区边缘向屏幕内延伸 1–64 px。细条外的感应区不会拦截点击 |
| 沿边感应长度 | 100% | 以面板所在边的中点为中心，取该边长度的 10%–100%。调小可减少两端误触 |
| 细条宽度 | 2 px | 调节收起时可见的细条粗细（1–5 px），不改变感应距离 |

**临时置顶** 默认使用全局快捷键 Ctrl+Alt+T。它会唤出隐藏或收起的面板，并暂时关闭鼠标穿透。再次按下快捷键、在面板上按 Esc 或切换到其他应用，即可恢复原来的置顶、穿透和显示设置。编辑时按 Esc 会先取消编辑。

右键选择「临时置顶快捷键…」可以更换、停用或清空快捷键。菜单会显示已生效的组合键。临时置顶和快速添加分别设置。如果快速添加已经使用 Ctrl+Alt+T，原快捷键会保留，请为临时置顶另选组合键。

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

除临时置顶和快速添加外，面板快捷键只在面板获得焦点时生效。按 ↑ / ↓ 选择任务，Esc 清除选择或退出临时置顶。托盘右键菜单里的「恢复默认布局」可以找回移出屏幕的面板，恢复默认折叠状态，并关闭窗口置顶、鼠标穿透和贴边模式。

## 设置

右键面板或托盘图标，或点击面板右上角的「…」。

- **开机自启动** 默认关闭。勾选后，程序在当前用户的 Windows 启动文件夹中创建 `DesktopTodoBoard.lnk`，下次登录时自动运行。使用 `--data` 指定的目录也会保留。取消勾选会移除快捷方式。移动程序前请先关闭自启动，在新位置重新开启。
- **主题设置** 点击色块选择背景颜色、字体颜色或主题色。拖动滑块调节背景透明度（0–100%）和文字大小（14–36）。窗口和面板会实时预览，点击「确定」保存，按 Esc 取消。「恢复默认主题」可单独重置外观。透明度为 100% 时保留极淡的背景，以便鼠标仍能点击和拖动面板。
- **语言 / Language** 可选跟随系统、简体中文、繁體中文或 English，切换后立即生效。默认跟随 Windows 显示语言，非中文系统使用英文。待办内容保持原样。
- **关于** 查看应用信息和开源许可。「前往官网 (GitHub)」会用默认浏览器打开 [DesktopTodoBoard 项目页](https://github.com/CandyTek/DesktopTodoBoard)。

## Windows 软件更新

右键面板或托盘图标，选择「检查更新…」立即检查。通过「更新频次」可选「每周一次」（默认）、「每天一次」或「仅手动」。自动检查在启动约 20 秒后按需进行，长时间运行时也会检查。每次检查后分别间隔 7 天或 24 小时。仅手动模式下不会自动联网检查。

发现新版时可以展开版本说明。选择「开始更新」后才会下载，校验通过后自动重启。选择「忽略此版本」可跳过该版本的自动提醒，下一版本仍会提示。「不再提示」会切换到仅手动，随时可以从右键菜单重新启用。手动检查仍会显示被忽略的版本。

程序通过 GitHub Releases 查询正式版，仅接受本项目对应版本的 Windows x64 ZIP，校验大小与 GitHub 提供的 SHA-256。待办和设置不参与网络请求。安装需要 Windows PowerShell 和可写的程序目录，只替换当前 EXE，保留自定义文件名、`--data` 路径和面板显示状态。也可从[发布页](https://github.com/CandyTek/DesktopTodoBoard/releases/latest)下载并手动替换。

## 数据和备份

Windows 右键面板或托盘图标，选择「打开数据文件夹」。默认目录是 `%LOCALAPPDATA%\DesktopTodoBoard\`。

| 文件 | 用途 |
| --- | --- |
| `board.json` | UTF-8 可读清单。工作区、待办、回收站各自按数组顺序排列 |
| `board.json.bak` | Windows 上一次保存前的清单 |
| `settings.ini` | 面板位置、折叠、颜色、快捷键和语言 |
| `webdav.dpapi` | 当前 Windows 用户的加密连接配置 |
| `webdav.state` | 上次同步的本地基线，包含清单内容。请妥善保管 |

**从 1.1 及更早版本升级**　先退出旧版。新版首次启动时，如果没有 `board.json`，会导入同目录的 `board.md`，保留分区、顺序、多行、完成状态和回收站。旧的 `# Todo` 清单归入默认工作区。旧文件不会被改写。此后应用只读写 JSON，旧版无法看到后续修改。同步基线存在时若主文件丢失，程序会停止写入，避免用空清单覆盖现有数据。

可以直接编辑 Windows 的 `board.json`，保存后按 F5 或运行 `DesktopTodoBoard.exe --reload`。工作区名称须非空且唯一。保留已有的 `id`，新记录可省略它，程序会补上。布尔字段省略时为 false。以下是可导入的最小示例。

```json
{
  "version": 1,
  "workspaces": [
    {
      "name": "工作",
      "tasks": [
        { "text": "确认发版时间", "pinned": true },
        { "text": "发送会议纪要", "done": true },
        { "text": "整理本周计划\n周五前提交", "unplanned": true }
      ],
      "trash": []
    }
  ]
}
```

Windows 保存时先写临时文件，再替换原文件。检测到外部修改时会拒绝覆盖。还原时，先暂停自动同步并退出程序，另存现有清单，再把备份复制为 `board.json`。确认内容后再同步。Android 通过系统文件选择器导入或导出，导入会建立独立副本，保留现有工作区。同名副本自动添加序号。

同一登录会话只运行一个实例。退出已有实例后，可以执行 `DesktopTodoBoard.exe --data "D:\Todo"` 使用自定义数据目录，该模式不会自动导入旧皮肤。

## 从源码构建

### Windows

使用 Visual Studio 2022 的「使用 C++ 的桌面开发」工作负载，包含 Windows SDK、CMake 和 Ninja。在 PowerShell 中运行以下命令。

```powershell
.\build.cmd
.\dist\DesktopTodoBoard.exe
```

脚本生成 x64 Release 程序，执行 CTest，并将程序、说明和许可放进 `dist`。发布文件更新前请先退出正在运行的同路径程序。测试使用临时目录。在仓库根目录执行 `.\build\Release\BoardTests.exe --preview` 可用示例任务重新绘制预览，`--check-import` 可只读检查当前用户的旧清单。

首次配置时 CMake 会下载并校验固定版本的更新库与 nlohmann/json。已有本地副本时，可在 CMake 配置命令中传入 `-DFETCHCONTENT_SOURCE_DIR_AUTOUPDATER=路径` 和 `-DFETCHCONTENT_SOURCE_DIR_BOARD_JSON=路径`。程序版本默认取自 `CMakeLists.txt`，发布工作流会使用标签中的三段数字覆盖版本，并在打包前核对 EXE 的版本资源。

### Android

使用 JDK 17 或 21 和 Android SDK Platform 35。可在 Android Studio 打开 `android`，也可在仓库根目录运行以下命令。将 `SERIAL` 替换成 `adb devices` 中指定测试机的序列号。

```powershell
git submodule update --init github-rc-updater-android
.\android\gradlew.bat -p android :app:assembleDebug :app:assembleDebugAndroidTest :app:lintDebug :app:checkPlatformOnly :updater:testDebugUnitTest
adb -s SERIAL install -r android\app\build\outputs\apk\debug\app-debug.apk
adb -s SERIAL install -t -r android\app\build\outputs\apk\androidTest\debug\app-debug-androidTest.apk
adb -s SERIAL shell am instrument -w com.candytek.todoboard.test/com.candytek.todoboard.DeviceChecks
```

应用使用 Java 11、XML 和 Android 平台 API。`checkPlatformOnly` 只允许仓库固定版本的原生 Java 更新模块，调试版和正式版均不加载 Support 或 AndroidX。测试使用内存 WebDAV 和示例数据。使用同一证书才能正常覆盖升级，卸载会清除本地清单和桌面控件。

在 Windows 设置 `JAVA_HOME`、`ANDROID_HOME`，安装 SDK Build Tools 35.0.0 后，在 PowerShell 7 运行 `.\android\package-release.ps1 -KeyStore <密钥库路径>`。签名工具会提示输入密码。自动构建可通过进程环境变量 `DTB_ANDROID_KEYSTORE` 和 `DTB_ANDROID_SIGNING` 传入路径与口令。多密钥文件可用 `-KeyAlias` 选择别名。脚本核对 Gradle 包装器、测试、清单元数据和发布证书，在 `dist/v版本号` 写入 `desktoptodoboard.apk`、其 SHA-256 文件和 `updates.json`。依赖已缓存时可用 `-Offline`。自行发行时需用 `-CertificateSha256` 指定自己的证书指纹，并修改更新仓库。请勿提交签名材料。

**双端发布**　保持 CMake 版本和 Android 的 `versionName` 一致，每次递增 `versionCode`。将上述三个文件和同一标签的 Windows ZIP、校验文件放在同一份 GitHub Release 中。保留 APK 文件名和大小写，以便两端分别识别自己的更新。打包 Windows 时使用全新的 CMake 安装目录，避免混入旧版本和本机数据。

## 手动发布 Windows 版本

以下工作流只生成 Windows 文件。双端联合发布时请按上节操作，以免最新版本缺少 APK 和备用更新清单。

打开 [Actions → 发布 Windows 版本](https://github.com/CandyTek/DesktopTodoBoard/actions/workflows/windows-release.yml)，点击 **Run workflow**，保留 `main` 分支，再点击 **Run workflow** 确认。

版本号留空时自动生成 `v年.月.工作流运行序号`（按 UTC 计算），也可填写 `v1.0.0` 或 `1.0.0`。已有标签不会被覆盖。构建和测试通过后，工作流会将 `dist` 打成 ZIP，连同 SHA-256 校验文件一起发布到 GitHub Releases，并标记为最新版本。普通推送和拉取请求不会发布版本。

## 实现与许可

DesktopTodoBoard 沿用 MIT 许可。面板获得焦点时按 F1，或右键面板或托盘图标选择「开源许可…」可离线查看 LightSticker、DeskNote、更新库与 JSON 库的来源、版权声明与完整许可。四份许可均嵌入 EXE。

- 基于 [JasperZhang320/LightSticker](https://github.com/JasperZhang320/LightSticker/tree/1b6b7208ef8478366ea6e08d1baca212504d2b14) 改造，保留 MIT 许可，见 [LICENSE](../LICENSE)。将多便签窗口改为单清单，并重写绘制、输入、排序和持久化。
- 桌面归属与置底逻辑参考 [yophon/DeskNote](https://github.com/yophon/desknote/blob/647a4730e6b30117e9f73bb4dc4e14e0a2e33332/src/win/window_win.cpp)，见 [LICENSE-DeskNote](../LICENSE-DeskNote)。桌面模式下用 Progman 作为窗口所有者，限制 Z 顺序。Explorer 重建时尝试重新挂接。第三方桌面外壳或拒绝最小化的窗口可能遮挡面板。
- Android 更新使用 [CandyTek/github-rc-updater-android](https://github.com/CandyTek/github-rc-updater-android)，APK 的 `assets/rc-updater/` 包含 Apache 2.0 许可和 NOTICE。
- Windows 更新使用 [CandyTek/github-releases-autoupdater](https://github.com/CandyTek/github-releases-autoupdater)。发行包中的 `LICENSE-Autoupdater` 包含其 MIT 许可。
- Windows 的 JSON 读写使用 [nlohmann/json](https://github.com/nlohmann/json)，发行包内的 `LICENSE-json` 收录其 MIT 许可。
- C++17、Win32、GDI+ 和原生 EDIT 输入框，静态链接 MSVC 运行库。逐像素透明绘制，空闲时阻塞等待消息。计时器用于重试挂接桌面、长列表拖动滚动、贴边感应与动画、同步和定时检查更新。
