#pragma once
#include <windows.h>

enum class Language { system, simplified, traditional, english };

inline Language systemLanguage(LANGID id) {
    if (PRIMARYLANGID(id) != LANG_CHINESE)
        return Language::english;
    switch (SUBLANGID(id)) {
    case SUBLANG_CHINESE_TRADITIONAL:
    case SUBLANG_CHINESE_HONGKONG:
    case SUBLANG_CHINESE_MACAU:
        return Language::traditional;
    default:
        return Language::simplified;
    }
}

namespace label {
struct Text {
    LPCWSTR simplified, traditional, english;
    LPCWSTR get(Language language) const {
        if (language == Language::system)
            language = systemLanguage(GetUserDefaultUILanguage());
        if (language == Language::traditional) return traditional;
        if (language == Language::english) return english;
        return simplified;
    }
};

inline constexpr Text title{L"桌面待办", L"桌面待辦", L"DesktopTodoBoard"};
inline constexpr Text dav{L"WebDAV 同步", L"WebDAV 同步", L"WebDAV sync"};
inline constexpr Text davSettings{L"同步设置…", L"同步設定…", L"Sync settings…"};
inline constexpr Text davUrl{L"同步文件夹地址（HTTPS）", L"同步資料夾位址（HTTPS）", L"Sync folder URL (HTTPS)"};
inline constexpr Text davUser{L"账号", L"帳號", L"Account"};
inline constexpr Text davPass{L"应用密码", L"應用密碼", L"App password"};
inline constexpr Text davSaved{L"留空沿用已保存的密码", L"留空沿用已儲存的密碼", L"Leave blank to keep the saved password"};
inline constexpr Text davAuto{L"自动同步（修改后及每 5 分钟检查）", L"自動同步（修改後及每 5 分鐘檢查）", L"Sync automatically after edits and every 5 minutes"};
inline constexpr Text davHint{
    L"使用坚果云第三方应用密码。所有设备填写同一文件夹地址。首次同步将合并全部工作区和回收站，云端以可读数据保存。",
    L"使用堅果雲第三方應用密碼。所有裝置填寫同一資料夾位址。首次同步將合併全部工作區和回收筒，雲端以可讀資料儲存。",
    L"Use an app password and the same folder on every device. Sync merges all workspaces and trash. Files are readable on the server."};
inline constexpr Text davInvalid{L"请检查 HTTPS 地址、账号和应用密码。更换地址或账号时需重新输入密码。", L"請檢查 HTTPS 位址、帳號及應用密碼。變更位址或帳號時需重新輸入密碼。", L"Check the HTTPS URL, account and app password. Re-enter the password after changing the URL or account."};
inline constexpr Text davSave{L"保存并同步", L"儲存並同步", L"Save and sync"};
inline constexpr Text davForget{L"断开连接", L"中斷連線", L"Disconnect"};
inline constexpr Text davForgetAsk{L"移除本机凭据并停止同步？本机和云端清单都会保留。", L"移除本機憑證並停止同步？本機和雲端清單都會保留。", L"Forget credentials and stop syncing? Local and remote lists will be kept."};
inline constexpr Text davIdle{L"未连接", L"未連線", L"Disconnected"};
inline constexpr Text davNow{L"立即同步", L"立即同步", L"Sync now"};
inline constexpr Text davBusy{L"正在同步…", L"正在同步…", L"Syncing…"};
inline constexpr Text davOk{L"同步完成", L"同步完成", L"Synced"};
inline constexpr Text davError{L"同步未完成，请检查网络和文件夹权限。", L"同步未完成，請檢查網路和資料夾權限。", L"Check the network and folder permissions."};
inline constexpr Text davAuth{L"登录失败，请检查账号、应用密码及访问权限。", L"登入失敗，請檢查帳號、應用密碼及存取權限。", L"Check your account, app password and permissions."};
inline constexpr Text davNoTag{L"服务器未提供可用于并发保护的 ETag，已停止写入。", L"伺服器未提供可用的 ETag，已停止寫入。", L"Server did not supply a strong ETag. Writes stopped."};
inline constexpr Text davDataError{L"同步数据或本地文件异常，请检查后重新载入。", L"同步資料或本機檔案異常，請檢查後重新載入。", L"Check local files and sync data, then reload."};
inline constexpr Text updates{L"软件更新", L"軟體更新", L"Software update"};
inline constexpr Text checkNow{L"检查更新…", L"檢查更新…", L"Check for updates…"};
inline constexpr Text frequency{L"更新频次", L"更新頻率", L"Update frequency"};
inline constexpr Text weekly{L"每周一次", L"每週一次", L"Weekly"};
inline constexpr Text daily{L"每天一次", L"每天一次", L"Daily"};
inline constexpr Text manual{L"仅手动", L"僅手動", L"Manual only"};
inline constexpr Text checking{L"正在检查更新…", L"正在檢查更新…", L"Checking for updates…"};
inline constexpr Text downloading{L"正在下载并校验更新…", L"正在下載並驗證更新…", L"Downloading and verifying the update…"};
inline constexpr Text preparing{L"正在准备重启…", L"正在準備重新啟動…", L"Preparing to restart…"};
inline constexpr Text currentVersion{L"当前版本  v", L"目前版本  v", L"Current version  v"};
inline constexpr Text upToDate{L"已是最新版本", L"已是最新版本", L"You're up to date"};
inline constexpr Text newVersion{L"发现新版本  v", L"發現新版本  v", L"Update available  v"};
inline constexpr Text notes{L"版本说明", L"版本說明", L"Release notes"};
inline constexpr Text later{L"稍后", L"稍後", L"Later"};
inline constexpr Text startUpdate{L"开始更新\n校验后自动重启，保留待办和设置。", L"開始更新\n驗證後自動重新啟動，保留待辦和設定。",
                                  L"Start update\nRestart after verification. Your tasks and settings are kept."};
inline constexpr Text ignoreVersion{L"忽略此版本\n有更新版本时再提醒。", L"忽略此版本\n有更新版本時再提醒。",
                                    L"Skip this version\nNotify me about newer releases."};
inline constexpr Text stopUpdates{L"不再提示\n改为仅手动检查，可在右键菜单中重新开启。", L"不再提示\n改為僅手動檢查，可在右鍵選單中重新開啟。",
                                  L"Don't remind me again\nSwitch to manual checks. Change this in the context menu."};
inline constexpr Text updateError{L"检查更新失败", L"檢查更新失敗", L"Could not check for updates"};
inline constexpr Text installError{L"无法安装更新，原程序已保留。", L"無法安裝更新，原程式已保留。", L"Could not install the update. Your app is unchanged."};
inline constexpr Text noPackage{L"此版本没有可验证的 Windows x64 更新包。", L"此版本沒有可驗證的 Windows x64 更新套件。",
                               L"This release has no verifiable Windows x64 package."};
inline constexpr Text updateSaveError{L"无法保存更新设置，请检查数据目录的写入权限。", L"無法儲存更新設定，請檢查資料目錄的寫入權限。",
                                      L"Could not save update settings. Check write access to your data folder."};
inline constexpr Text tip{L"桌面待办 · 右键打开菜单", L"桌面待辦 · 按右鍵開啟選單", L"DesktopTodoBoard · Right-click for menu"};
inline constexpr Text clickTip{L"桌面待办 · 右键此图标可关闭鼠标穿透", L"桌面待辦 · 按右鍵可關閉滑鼠穿透", L"DesktopTodoBoard · Right-click here to turn off click-through"};
inline constexpr Text list{L"待办清单", L"待辦清單", L"To-do list"};
inline constexpr Text empty{L"还没有待办", L"還沒有待辦", L"No tasks yet"};
inline constexpr Text addHint{L"点击这里添加一项", L"按這裡新增一項", L"Click here to add a task"};
inline constexpr Text add{L"添加待办", L"新增待辦", L"Add task"};
inline constexpr Text hide{L"折叠已完成", L"摺疊已完成", L"Fold done"};
inline constexpr Text show{L"展开已完成", L"展開已完成", L"Show done"};
inline constexpr Text editTitle{L"编辑待办", L"編輯待辦", L"Edit task"};
inline constexpr Text editHint{L"输入待办，按回车保存", L"輸入待辦，按 Enter 儲存", L"Enter a task and press Enter to save"};
inline constexpr Text confirm{L"确认删除", L"確認刪除", L"Confirm deletion"};
inline constexpr Text prompt{L"确定将这条待办移到回收站吗？", L"確定要將這項待辦移到資源回收筒嗎？", L"Move this task to the trash?"};
inline constexpr Text edit{L"编辑\tF2", L"編輯\tF2", L"Edit\tF2"};
inline constexpr Text remove{L"移到回收站\tDel", L"移到資源回收筒\tDel", L"Move to trash\tDel"};
inline constexpr Text restore{L"恢复上次删除\tCtrl+Z", L"復原上次刪除\tCtrl+Z", L"Undo deletion\tCtrl+Z"};
inline constexpr Text options{L"待办设置", L"待辦設定", L"Task settings"};
inline constexpr Text arrows{L"显示上下箭头", L"顯示上下箭頭", L"Show up and down arrows"};
inline constexpr Text editButton{L"显示编辑按钮", L"顯示編輯按鈕", L"Show edit button"};
inline constexpr Text completed{L"已完成", L"已完成", L"Completed"};
inline constexpr Text unplanned{L"未规划", L"未規劃", L"Unplanned"};
inline constexpr Text inProgress{L"进行中", L"進行中", L"In progress"};
inline constexpr Text pinned{L"置顶", L"置頂", L"Pinned"};
inline constexpr Text pin{L"置顶任务", L"置頂任務", L"Pin task"};
inline constexpr Text unpin{L"取消置顶", L"取消置頂", L"Unpin task"};
inline constexpr Text quickAdd{L"快速添加", L"快速新增", L"Quick add"};
inline constexpr Text quickHint{L"Enter 保存   Esc 取消", L"Enter 儲存   Esc 取消", L"Enter to save   Esc to cancel"};
inline constexpr Text hotkey{L"快速添加快捷键…", L"快速新增快捷鍵…", L"Quick add shortcut…"};
inline constexpr Text raiseHotkey{L"临时置顶快捷键…", L"暫時置頂快捷鍵…", L"Temporary pin shortcut…"};
inline constexpr Text raiseHint{
    L"使用 Ctrl 或 Alt 组合键，或功能键。\r\n再按一次、按 Esc 或切换应用即可还原。",
    L"使用 Ctrl 或 Alt 組合鍵，或功能鍵。\r\n再按一次、按 Esc 或切換應用程式即可還原。",
    L"Use Ctrl or Alt with a key, or a function key.\r\nPress again, press Esc or switch apps to restore."};
inline constexpr Text enableKey{L"启用全局快捷键", L"啟用全域快捷鍵", L"Enable global shortcut"};
inline constexpr Text clear{L"清空", L"清除", L"Clear"};
inline constexpr Text keyHint{L"请按含 Ctrl 或 Alt 的组合键，或使用功能键。", L"請按含 Ctrl 或 Alt 的組合鍵，或使用功能鍵。", L"Use Ctrl or Alt with another key, or a function key."};
inline constexpr Text keyError{L"快捷键无效或已被占用，请换一个组合键。", L"快捷鍵無效或已被占用，請換一組快捷鍵。", L"Shortcut invalid or in use. Choose a different shortcut."};
inline constexpr Text plan{L"移到进行中\tCtrl+P", L"移到進行中\tCtrl+P", L"Start task\tCtrl+P"};
inline constexpr Text unplan{L"移到未规划\tCtrl+P", L"移到未規劃\tCtrl+P", L"Mark as unplanned\tCtrl+P"};
inline constexpr Text defaultWorkspace{L"默认工作区", L"預設工作區", L"Default"};
inline constexpr Text newWorkspace{L"新建工作区", L"新增工作區", L"New workspace"};
inline constexpr Text renameWorkspace{L"重命名工作区", L"重新命名工作區", L"Rename workspace"};
inline constexpr Text deleteWorkspace{L"删除工作区", L"刪除工作區", L"Delete workspace"};
inline constexpr Text moveWorkspace{L"移动到工作区", L"移動到工作區", L"Move to workspace"};
inline constexpr Text workspaceName{L"工作区名称", L"工作區名稱", L"Workspace name"};
inline constexpr Text invalidName{L"请输入非空且不重复的名称。", L"請輸入非空且不重複的名稱。", L"Enter a unique, non-empty name."};
inline constexpr Text deleteWorkspacePrompt{
    L"确定删除此工作区及其全部待办和回收站记录吗？此操作无法撤销。",
    L"確定刪除此工作區及其全部待辦和資源回收筒記錄嗎？此操作無法復原。",
    L"Delete this workspace, including all tasks and trash? This cannot be undone."};
inline constexpr Text confirmDelete{L"删除前二次确认", L"刪除前再次確認", L"Confirm before deleting"};
inline constexpr Text compact{L"精简模式", L"精簡模式", L"Compact mode"};
inline constexpr Text lock{L"锁定位置和大小", L"鎖定位置和大小", L"Lock position and size"};
inline constexpr Text alwaysOnTop{L"窗口置顶", L"視窗置頂", L"Always on top"};
inline constexpr Text clickThrough{L"鼠标穿透（托盘可关闭）", L"滑鼠穿透（可從系統匣關閉）", L"Click-through (undo from tray)"};
inline constexpr Text edgeMode{L"贴边模式（移开自动隐藏）", L"貼邊模式（移開自動隱藏）", L"Auto-hide at screen edges"};
inline constexpr Text edgeRange{L"贴边激活范围…", L"貼邊感應範圍…", L"Edge activation area…"};
inline constexpr Text edgeDepth{L"向内感应距离", L"向內感應距離", L"Hover depth"};
inline constexpr Text edgeLength{L"沿边感应长度", L"沿邊感應長度", L"Hover length"};
inline constexpr Text edgeStrip{L"细条宽度", L"細條寬度", L"Strip width"};
inline constexpr Text edgeDefaults{L"恢复默认值", L"還原預設值", L"Reset to defaults"};
inline constexpr Text edgeHint{
    L"面板收起后，在蓝色区域内悬停即可展开。\r\n感应长度按面板边长的百分比计算，细条和感应区沿边居中。",
    L"面板收起後，將滑鼠移至藍色區域停留即可展開。\r\n感應長度以面板邊長的百分比計算，細條和感應區沿邊置中。",
    L"Hover in the blue area to reveal the hidden panel.\r\nThe strip and hover area are centered along the panel edge."};
inline constexpr Text reset{L"恢复默认布局", L"還原預設版面配置", L"Reset layout"};
inline constexpr Text reload{L"重新载入\tF5", L"重新載入\tF5", L"Reload\tF5"};
inline constexpr Text folder{L"打开数据文件夹", L"開啟資料所在的資料夾", L"Open data folder"};
inline constexpr Text folderError{L"无法打开数据文件夹", L"無法開啟資料所在的資料夾", L"Could not open data folder"};
inline constexpr Text hidePanel{L"隐藏面板", L"隱藏面板", L"Hide panel"};
inline constexpr Text showPanel{L"显示面板", L"顯示面板", L"Show panel"};
inline constexpr Text exitApp{L"退出", L"結束", L"Exit"};
inline constexpr Text startup{L"开机自启动", L"開機自動啟動", L"Start with Windows"};
inline constexpr Text language{L"语言 / Language", L"語言 / Language", L"Language / 语言"};
inline constexpr Text system{L"跟随系统", L"跟隨系統", L"Use system language"};
inline constexpr Text theme{L"主题设置", L"主題設定", L"Theme settings"};
inline constexpr Text background{L"背景颜色", L"背景顏色", L"Background color"};
inline constexpr Text foreground{L"字体颜色", L"字型顏色", L"Text color"};
inline constexpr Text accent{L"主题色", L"主題色", L"Accent color"};
inline constexpr Text transparency{L"背景透明度", L"背景透明度", L"Transparency"};
inline constexpr Text font{L"文字大小", L"文字大小", L"Text size"};
inline constexpr Text defaults{L"恢复默认主题", L"還原預設主題", L"Reset theme"};
inline constexpr Text ok{L"确定", L"確定", L"OK"};
inline constexpr Text cancel{L"取消", L"取消", L"Cancel"};
inline constexpr Text close{L"关闭", L"關閉", L"Close"};
inline constexpr Text about{L"关于", L"關於", L"About"};
inline constexpr Text description{L"桌面待办清单 · 适用于 Windows 10 和 11", L"桌面待辦清單 · 適用於 Windows 10 和 11", L"A desktop to-do list for Windows 10 and 11"};
inline constexpr Text website{L"前往官网 (GitHub)", L"前往官網 (GitHub)", L"Project website (GitHub)"};
inline constexpr Text licenses{L"开源许可", L"開放原始碼授權", L"Open-source licenses"};
inline constexpr Text lightSticker{L"基于 LightSticker 修改", L"以 LightSticker 為基礎修改", L"Based on LightSticker"};
inline constexpr Text deskNote{L"桌面置底逻辑参考 DeskNote", L"桌面置底邏輯參考 DeskNote", L"Desktop positioning adapted from DeskNote"};
inline constexpr Text licenseError{L"许可资源读取失败", L"無法讀取授權資源", L"Could not read the license resource."};
inline constexpr Text startupError{L"无法更改开机自启动。请检查权限和程序路径长度。", L"無法變更開機自動啟動。請檢查權限和程式路徑長度。", L"Could not change the startup setting. Check permissions and path length."};
inline constexpr Text webError{L"无法打开浏览器。请访问", L"無法開啟瀏覽器。請前往", L"Could not open the browser. Visit"};
inline constexpr Text settingsError{L"无法保存设置。请检查 settings.ini 的写入权限。", L"無法儲存設定。請檢查 settings.ini 的寫入權限。", L"Could not save settings. Check write access to settings.ini."};
inline constexpr Text saveError{
    L"无法保存。请检查磁盘权限或文件是否被外部修改。\n若文件已更改，请先复制输入内容，取消编辑后按 F5 重新载入。",
    L"無法儲存。請檢查磁碟權限或檔案是否已被修改。\n若檔案已變更，請先複製輸入內容，取消編輯後按 F5 重新載入。",
    L"Could not save. Check disk permissions and external changes.\nIf the file changed, copy your input, cancel editing and press F5 to reload."};
inline constexpr Text reloadError{
    L"读取失败。请检查 board.json 的编码和清单格式，当前列表已保留。",
    L"讀取失敗。請檢查 board.json 的編碼和清單格式，目前清單已保留。",
    L"Could not reload. Check the encoding and format of board.json. The current list was kept."};
inline constexpr Text openError{
    L"无法打开待办数据。请检查目录权限、board.json 格式或旧文件编码。\n没有覆盖原始文件。",
    L"無法開啟待辦資料。請檢查資料夾權限、board.json 格式或舊檔案編碼。\n未覆寫原始檔案。",
    L"Could not open tasks. Check folder permissions, board.json format or legacy file encoding.\nThe original files were left intact."};
} // namespace label
