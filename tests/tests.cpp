#include "panel.h"
#include "updates.h"
#include "board_version.h"
#include <objidl.h>
#include <gdiplus.h>
#include <shlobj.h>
#include <wrl/client.h>
#include <algorithm>
#include <iostream>
#include <fstream>
#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            std::cerr << "failed: " #expr << " line " << __LINE__;                                           \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

int checkUpdates(const fs::path &ini) {
    using namespace updates;
    constexpr std::int64_t day = 86400, now = 3200000000;
    Settings s;
    s.load(ini);
    CHECK(s.frequency == Frequency::weekly && s.due(now));
    s.lastCheck = now;
    CHECK(!s.due(now + 7 * day - 1) && s.due(now + 7 * day));
    s.frequency = Frequency::daily;
    CHECK(!s.due(now + day - 1) && s.due(now + day));
    CHECK(s.due(now - 10)); // A clock correction cannot block checks forever.
    s.ignored = L"1.10.0";
    CHECK(!s.notify(L"1.10.0", false) && s.notify(L"1.10.0", true));
    CHECK(s.notify(L"1.10.1", false));
    s.frequency = Frequency::manual;
    CHECK(!s.due(now + day * 365) && !s.notify(L"2.0.0", false) && s.notify(L"1.10.0", true));
    CHECK(s.save(ini));
    Settings reloaded;
    reloaded.load(ini);
    CHECK(reloaded.lastCheck == now && reloaded.ignored == s.ignored && reloaded.frequency == Frequency::manual);
    CHECK(GetPrivateProfileIntW(L"Panel", L"Font", 0, ini.c_str()) == 18);
    CHECK(WritePrivateProfileStringW(L"Updates", L"Frequency", L"99", ini.c_str()));
    reloaded.load(ini);
    CHECK(reloaded.frequency == Frequency::weekly);
    CHECK(!newer(BOARD_VERSION, BOARD_VERSION));
    CHECK(newer("1.9.1", "1.10.0") && !newer("1.10.0", "1.9.1"));
    CHECK(!newer("1.0.0", "2.0.0-rc.1") && !newer("1.0.0", "2.0") && !newer("1.0.0", "2..2"));
    CHECK(!newer("1.0.0", "70000.0.0") && !newer("1.0.0", "v2.0.0"));
    CAutoUpdaterGithub updater("CandyTek/DesktopTodoBoard", "1.9.0", newer);
    updater.setAssetFilter(matchesPackage);
    const auto log = updater.parseReleases(R"([
        {"tag_name":"v1.8.0"}, {"tag_name":"v1.9.0"}, {"tag_name":"v3.0.0","draft":true},
        {"tag_name":"v2.0.0","prerelease":true}, {"tag_name":"v1.11.0-beta"},
        {"tag_name":"v1.10.0", "assets":[
            {"browser_download_url":"https://github.com/CandyTek/DesktopTodoBoard/releases/download/v1.10.0/DesktopTodoBoard-v1.10.0-windows-arm64.zip"},
            {"browser_download_url":"https://github.com/CandyTek/DesktopTodoBoard/releases/download/v1.10.0/DesktopTodoBoard-v1.10.0-windows-x64.zip","size":200,
             "digest":"sha256:f000000000000000000000000000000000000000000000000000000000000000"}]},
        {"tag_name":"v1.9.3"}
    ])");
    auto release = latest(log);
    CHECK(log.size() == 3 && release && release->versionString == "1.10.0");
    CHECK(release->versionUpdateSha256.size() == 64 && release->versionUpdateSize == 200);
    CHECK(!matchesPackage("1.10.1", release->versionUpdateUrl));
    CHECK(!matchesPackage("1.10.0", release->versionUpdateUrl + ".sha256"));
    CHECK(!latest({log[0]}));
    return 0;
}

int checkDocking() {
    // Work area to the left of the primary screen, with a taskbar at the top.
    RECT work{-1600, 40, 0, 940};
    SIZE size{600, 300};
    POINT middle{-1100, 300};
    CHECK(nearestEdge(work, middle, size, 28) == DockEdge::none);
    CHECK(nearestEdge(work, {-1601, 300}, size, 28) == DockEdge::left);
    CHECK(nearestEdge(work, {-1100, 68}, size, 28) == DockEdge::top);
    CHECK(nearestEdge(work, {-620, 300}, size, 28) == DockEdge::right);
    CHECK(nearestEdge(work, {-1100, 625}, size, 28) == DockEdge::bottom);
    CHECK(nearestEdge(work, {-614, 43}, size, 28) == DockEdge::top);
    CHECK(nearestEdge(work, {-1100, 69}, size, 28) == DockEdge::none);
    CHECK(nearestEdge(work, {-1100, 55}, {600, 870}, 28) == DockEdge::none);
    CHECK(nearestEdge(work, {-1600, 42}, {1600, 300}, 28) == DockEdge::top);
    CHECK(nearestEdge(work, {-1610, 300}, {1600, 300}, 28) == DockEdge::left);
    CHECK(fitPanel(work, middle, {900, 450}, DockEdge::right).x == -900);
    CHECK(fitPanel(work, middle, {900, 450}, DockEdge::bottom).y == 490);
    CHECK(fitPanel(work, {-2000, 1100}, size, DockEdge::none).y == 640);

    DockSlide slide;
    CHECK(slide.open() && !slide.tick(100, false));
    CHECK(!slide.tick(200, true)); // A short excursion must not hide the panel.
    CHECK(!slide.tick(1000, false));
    slide.pause();
    CHECK(!slide.tick(2000, false));
    CHECK(slide.tick(2000 + DockSlide::hideDelay, false) && slide.moving());
    CHECK(slide.tick(2000 + DockSlide::hideDelay + DockSlide::duration / 2, false));
    auto mid = slide.frame({-1600, 300}, size, DockEdge::left, 6, 100);
    CHECK(mid.size.cx == 303 && mid.source.x == 297 && mid.pos.x == work.left);
    CHECK(slide.tick(3000, false) && slide.folded() && !slide.moving());
    for (int dpi : {96, 120, 144, 192}) {
        DockRange range;
        int strip = MulDiv(range.strip, dpi, 96);
        int depth = MulDiv(range.depth, dpi, 96);
        for (auto edge : {DockEdge::left, DockEdge::top, DockEdge::right, DockEdge::bottom}) {
            POINT pos = fitPanel(work, middle, size, edge);
            auto frame = slide.frame(pos, size, edge, strip, range.lengthPercent);
            CHECK(frame.pos.x >= work.left && frame.pos.x + frame.size.cx <= work.right);
            CHECK(frame.pos.y >= work.top && frame.pos.y + frame.size.cy <= work.bottom);
            CHECK(frame.source.x + frame.size.cx <= size.cx && frame.source.y + frame.size.cy <= size.cy);
            if (edge == DockEdge::left || edge == DockEdge::right) {
                CHECK(frame.size.cx == strip && frame.size.cy == size.cy);
                CHECK(frame.pos.x == (edge == DockEdge::left ? work.left : work.right - strip));
            } else {
                CHECK(frame.size.cy == strip && frame.size.cx == size.cx);
                CHECK(frame.pos.y == (edge == DockEdge::top ? work.top : work.bottom - strip));
            }
            // The hidden window occupies only the visible pixels. Hover extends
            // inwards without reaching another display or the ends of a short strip.
            auto shortBar = slide.frame(pos, size, edge, strip, 50);
            RECT zone = dockBand(pos, size, edge, depth, 50);
            bool vertical = edge == DockEdge::left || edge == DockEdge::right;
            CHECK(zone.right - zone.left == (vertical ? depth : size.cx / 2));
            CHECK(zone.bottom - zone.top == (vertical ? size.cy / 2 : depth));
            CHECK(shortBar.size.cx == (vertical ? strip : size.cx / 2));
            CHECK(shortBar.size.cy == (vertical ? size.cy / 2 : strip));
            CHECK(zone.top == pos.y + (vertical ? 75 : edge == DockEdge::bottom ? size.cy - depth : 0));
            CHECK(zone.left == pos.x + (!vertical ? 150 : edge == DockEdge::right ? size.cx - depth : 0));
            RECT bar{shortBar.pos.x, shortBar.pos.y, shortBar.pos.x + shortBar.size.cx,
                     shortBar.pos.y + shortBar.size.cy};
            POINT justInside{(zone.left + zone.right) / 2, (zone.top + zone.bottom) / 2};
            CHECK(PtInRect(&zone, justInside) && !PtInRect(&bar, justInside));
            CHECK(PtInRect(&zone, {zone.left, zone.top}) && PtInRect(&zone, {zone.right - 1, zone.bottom - 1}));
            CHECK(!PtInRect(&zone, {zone.left - 1, zone.top}) && !PtInRect(&zone, {zone.left, zone.top - 1}));
            CHECK(!PtInRect(&zone, {zone.right, zone.top}) && !PtInRect(&zone, {zone.left, zone.bottom}));
        }
    }
    RECT tiny = dockBand({-9, 7}, {9, 3}, DockEdge::bottom, 64, 10);
    CHECK(tiny.left == -5 && tiny.right == -4 && tiny.top == 7 && tiny.bottom == 10);
    CHECK(!slide.tick(3100, true));
    CHECK(!slide.tick(3120, false) && slide.folded());
    CHECK(!slide.tick(3200, true));
    CHECK(slide.tick(3200 + DockSlide::showDelay, true));
    CHECK(slide.tick(3500, true) && slide.open() && !slide.moving());
    return 0;
}

int wmain(int argc, wchar_t **argv) {
    CHECK(checkDocking() == 0);
    auto dir = fs::temp_directory_path() / (L"BoardTests-" + std::to_wstring(GetCurrentProcessId()));
    CHECK(fs::create_directory(dir));
    std::ofstream(dir / "tasks.txt", std::ios::binary) << "\r\n\xb2\xe2\xca\xd4|x||\r\nitem|||\r\n";
    std::ofstream(dir / "trash.txt") << "旧任务\n";
    Store store{dir / "board.json", {}};
    auto importedData = store.open(dir);
    auto &b = importedData.current();
    CHECK(b.tasks.size() == 2 && b.tasks[0].text == L"测试" && b.tasks[0].done && !b.tasks[1].done);
    CHECK(b.trash.size() == 1 && b.trash.front().text == L"旧任务");
    b.restore();
    b.move(2, 1);
    b.toggle(1);
    CHECK(b.tasks[1].text == L"旧任务" && b.tasks[1].done && !b.tasks[2].done);
    b.tasks[1].text += L"\r\n第二行\r\n\r\n## Trash";
    b.erase(1);
    b.tasks.push_back({L"引号 ' \"  | 📝"});
    store.save(importedData);
    auto copyData = store.open(dir);
    auto &loaded = copyData.current();
    CHECK(loaded.tasks.back().text == b.tasks.back().text && loaded.trash.back().done);
    CHECK(loaded.trash.back().text == b.trash.back().text);
    CHECK(fs::exists(dir / "board.json.bak"));
    CHECK(loaded.id == b.id && loaded.tasks.back().id == b.tasks.back().id);
    std::ofstream(store.path) << "invalid";
    try {
        store.reload();
        CHECK(false);
    } catch (const std::exception &) {
    }
    try {
        store.save(importedData);
        CHECK(false);
    } catch (const std::runtime_error &) {
    }
    for (int i = 0; i < 24; ++i) {
        b.tasks.push_back({L"a"});
        b.erase(0);
    }
    CHECK(b.trash.size() == 20);
    fs::remove(store.path);
    store.snapshot.clear();
    auto markdown = dir / "board.md";
    const std::string multi = "# Workspace: 工作\n+* [ ] 备忘 📝\n  第二行\n## Trash\n+ [x] 复核\n# Workspace: 家庭\n* [ ] 鲜花\n";
    atomicWrite(markdown, multi);
    {
        Store upgrade{dir / "upgraded.json", {}};
        auto upgraded = upgrade.open({});
        CHECK(upgraded.size() == 2 && upgraded.current().tasks.size() == 1);
        auto &note = upgraded.current().tasks.front();
        CHECK(note.text == L"备忘 📝\r\n第二行" && note.pinned && note.unplanned && !note.done);
        CHECK(upgraded.current().trash.front().done && upgraded.current().trash.front().pinned);
        CHECK(upgraded.boards.back().tasks.front().group() == Group::unplanned);
        CHECK(readFile(markdown) == multi);
        CHECK(upgrade.open({}).current().tasks.front().id == note.id);
        atomicWrite(upgrade.path, R"({"version":1,"workspaces":[{"name":"例子","tasks":[{"text":"你好"}]}]})");
        auto minimal = upgrade.reload();
        CHECK(validId(minimal.current().id) && validId(minimal.current().tasks[0].id));
        CHECK(upgrade.reload().current().id == minimal.current().id);
        CHECK(!minimal.current().tasks[0].done);
    }
    std::ofstream(markdown) << "# Todo\n- [ ] 原有任务\n- [X] 完成\n## Trash\n- [ ] 已删除\n";
    store.defaultName = L"默认工作区";
    auto spaces = store.open(dir);
    CHECK(fs::exists(markdown) && fs::exists(store.path));
    CHECK(spaces.size() == 1 && spaces.current().name == L"默认工作区");
    CHECK(spaces.current().tasks[0].group() == Group::inProgress);
    CHECK(spaces.current().tasks[1].group() == Group::completed);
    CHECK(spaces.current().trash[0].text == L"已删除");
    CHECK(!spaces.setName(L"  ", true) && !spaces.setName(L"默认工作区", true));
    CHECK(spaces.setName(L"  个人  ", true) && spaces.active == 1 && spaces.current().name == L"个人");
    CHECK(spaces.current().tasks.empty() && spaces.current().trash.empty());
    CHECK(!spaces.setName(L"默认工作区", false));
    CHECK(spaces.setName(L"生活 & 旅行", false));
    spaces.current().tasks.push_back({L"预订酒店\r\n# Workspace: 工作", false, true, true});
    CHECK(spaces.current().tasks[0].group() == Group::pinned);
    spaces.current().toggle(0);
    spaces.current().erase(0);
    spaces.active = 0;
    spaces.current().tasks[0].pinned = true;
    spaces.transfer(0, 1);
    CHECK(spaces.current().tasks.size() == 1 && spaces.current().trash.size() == 1);
    CHECK(spaces.setName(L"空清单", true));
    store.save(spaces);
    auto readBack = store.reload();
    CHECK(readBack.size() == 3 && readBack.find(L"生活 & 旅行") == 1);
    CHECK(readBack.boards[2].tasks.empty() && readBack.boards[2].trash.empty());
    readBack.active = 1;
    CHECK(readBack.current().tasks.front().text == L"原有任务");
    CHECK(readBack.current().tasks.front().group() == Group::pinned);
    readBack.current().restore();
    CHECK(readBack.current().tasks.back().group() == Group::completed);
    readBack.current().toggle(1);
    CHECK(readBack.current().tasks.back().group() == Group::pinned);
    readBack.current().tasks.back().pinned = false;
    CHECK(readBack.current().tasks.back().group() == Group::unplanned);
    CHECK(readBack.current().tasks.back().text == L"预订酒店\r\n# Workspace: 工作");
    readBack.removeCurrent();
    CHECK(readBack.current().name == L"空清单");
    readBack.removeCurrent();
    readBack.removeCurrent();
    CHECK(readBack.size() == 1 && readBack.current().trash.front().text == L"已删除");
    std::ofstream(markdown) << "# Workspace: A\n# Workspace: A\n";
    try {
        Store invalid{dir / "bad.json", {}};
        invalid.open({});
        CHECK(false);
    } catch (const std::runtime_error &) {
    }
    CHECK(systemLanguage(0x0804) == Language::simplified); // Mainland China
    CHECK(systemLanguage(0x1004) == Language::simplified); // Singapore
    CHECK(systemLanguage(0x0404) == Language::traditional); // Taiwan
    CHECK(systemLanguage(0x0c04) == Language::traditional); // Hong Kong
    CHECK(systemLanguage(0x1404) == Language::traditional); // Macao
    CHECK(systemLanguage(0x0409) == Language::english);
    CHECK(systemLanguage(0x040c) == Language::english);
    auto ini = dir / L"settings.ini";
    std::ofstream(ini) << "[Panel]\nFont=18\nOpacity=140\n";
    CHECK(checkUpdates(ini) == 0);
    Preferences prefs;
    prefs.loadPreferences(ini);
    CHECK(!prefs.quickEnabled && !prefs.quickKey);
    CHECK(prefs.raiseEnabled && prefs.raiseKey == MAKEWORD('T', HOTKEYF_CONTROL | HOTKEYF_ALT));
    CHECK(!prefs.modes.alwaysOnTop && !prefs.modes.clickThrough && !prefs.modes.edgeMode);
    CHECK(prefs.modes.edge == DockEdge::none);
    CHECK(prefs.modes.range.depth == 8 && prefs.modes.range.lengthPercent == 100 && prefs.modes.range.strip == 2);
    for (auto group : groups) CHECK(prefs.folded(group) == (group == Group::completed));
    prefs.toggleFold(Group::completed);
    prefs.toggleFold(Group::pinned);
    prefs.toggleFold(Group::inProgress);
    prefs.quickEnabled = true;
    prefs.quickKey = MAKEWORD('J', 6);
    prefs.raiseEnabled = false;
    prefs.raiseKey = MAKEWORD('R', HOTKEYF_ALT);
    prefs.modes = {true, true, true, DockEdge::bottom, {24, 60, 1}};
    CHECK(prefs.language == Language::system && prefs.theme.background == 0x0c1018);
    CHECK(prefs.theme.font == 18 && prefs.theme.opacity == 140);
    prefs.language = Language::traditional;
    prefs.theme = {0x123456, 0, 0xff2222, 35, 255};
    CHECK(prefs.savePreferences(ini));
    Preferences restored;
    restored.loadPreferences(ini);
    CHECK(restored.quickEnabled && restored.quickKey == prefs.quickKey);
    CHECK(!restored.raiseEnabled && restored.raiseKey == prefs.raiseKey);
    CHECK(restored.modes.alwaysOnTop && restored.modes.clickThrough && restored.modes.edgeMode);
    CHECK(restored.modes.edge == DockEdge::bottom);
    CHECK(restored.modes.range.depth == 24 && restored.modes.range.lengthPercent == 60 && restored.modes.range.strip == 1);
    CHECK(restored.collapsed == prefs.collapsed && !restored.folded(Group::completed));
    CHECK(restored.language == Language::traditional && std::wstring(restored.tr(label::add)) == L"新增待辦");
    CHECK(Theme::colorRef(restored.theme.background) == RGB(0x12, 0x34, 0x56));
    CHECK(restored.theme.foreground == 0 && restored.theme.accent == 0xff2222);
    CHECK(restored.theme.font == 35 && restored.theme.opacity == 255);
    std::ofstream(ini) << "[Panel]\nFont=999\nOpacity=0\nAccent=16777216\nLanguage=100\n"
                          "Collapsed=16\nQuickEnabled=1\nQuickKey=65536\nRaiseEnabled=1\nRaiseKey=-1\n"
                          "EdgeMode=1\nDockEdge=99\nEdgeActivationWidth=-4\nEdgeLengthPercent=250\nEdgeStripWidth=0\n";
    restored.loadPreferences(ini);
    CHECK(restored.theme.font == Theme::maxFont && restored.theme.opacity == 1);
    CHECK(restored.theme.accent == Theme{}.accent && restored.language == Language::system);
    CHECK(restored.collapsed == Preferences::defaultCollapsed && !restored.quickEnabled && !restored.quickKey);
    CHECK(!restored.raiseEnabled && !restored.raiseKey);
    CHECK(restored.modes.edgeMode && restored.modes.edge == DockEdge::none);
    CHECK(restored.modes.range.depth == 1 && restored.modes.range.lengthPercent == 100 && restored.modes.range.strip == 1);
    std::ofstream(ini) << "[Panel]\nEdgeMode=0\nDockEdge=1\nEdgeActivationWidth=777\nEdgeLengthPercent=0\nEdgeStripWidth=9\n";
    restored.loadPreferences(ini);
    CHECK(!restored.modes.edgeMode && restored.modes.edge == DockEdge::none);
    CHECK(restored.modes.range.depth == 64 && restored.modes.range.lengthPercent == 10 && restored.modes.range.strip == 5);

    CHECK(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)));
    {
        // Exercise real Windows shortcuts without touching the user's Startup folder.
        auto shortcut = dir / L"DesktopTodoBoard.lnk";
        auto data = dir / L"我的 tasks";
        CHECK(setStartup(shortcut, true, data));
        Microsoft::WRL::ComPtr<IShellLinkW> link;
        Microsoft::WRL::ComPtr<IPersistFile> file;
        CHECK(SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))));
        CHECK(SUCCEEDED(link.As(&file)) && SUCCEEDED(file->Load(shortcut.c_str(), STGM_READ)));
        wchar_t value[1024]{}, exe[1024]{};
        CHECK(SUCCEEDED(link->GetPath(value, 1024, nullptr, SLGP_RAWPATH)));
        CHECK(GetModuleFileNameW(nullptr, exe, 1024) && fs::equivalent(exe, value));
        CHECK(SUCCEEDED(link->GetArguments(value, 1024)));
        CHECK(L"--data \"" + data.wstring() + L"\"" == value);
        CHECK(setStartup(shortcut, false, {}) && !fs::exists(shortcut));
        CHECK(setStartup(shortcut, true, {}));
        CHECK(SUCCEEDED(file->Load(shortcut.c_str(), STGM_READ)));
        CHECK(SUCCEEDED(link->GetArguments(value, 1024)) && !*value);
        CHECK(setStartup(shortcut, false, {}) && !fs::exists(shortcut));
    }
    CoUninitialize();
    fs::remove_all(dir);
    Panel p;
    p.board().tasks = {{L"一\r\n二"}, {L"完成", true}, {L"三"}, {L"待定", false, true},
                       {L"置顶", false, false, true}};
    p.sync();
    CHECK(p.confirmDelete && p.buttons()==1 && p.rows==std::vector<int>({4,0,2,3}));
    CHECK(p.lines()==9 && p.hit(100,p.top()+4*p.line()).index==1);
    CHECK(!p.sameGroup(0,1) && p.sameGroup(1,2) && !p.sameGroup(2,3));
    CHECK(p.sections.size() == 4 && p.sections[1].count == 2);
    CHECK((p.hit(35, p.top()+5) == Hit{Action::section, -1, Group::pinned}));
    CHECK((p.hit(100, p.top()+8*p.line()) == Hit{Action::section, -1, Group::completed}));
    CHECK(p.hit(936, p.rowY(0)+5).action==Action::row);
    p.showEdit=true;
    CHECK(p.hit(936,p.rowY(0)+5).action==Action::edit);
    p.showEdit=false;
    p.showArrows=true;
    CHECK(p.hit(936,p.rowY(1)+5).action==Action::down);
    CHECK(p.hit(936,p.rowY(2)+5).action==Action::none);
    p.toggleFold(Group::completed);
    p.sync();
    CHECK(p.rows == std::vector<int>({4,0,2,3,1}) && p.lines() == 10);
    for (auto group : groups) p.toggleFold(group);
    p.sync();
    CHECK(p.count() == 0 && p.lines() == 4);
    for (int i = 0; i < 4; ++i) {
        CHECK(p.rowAt(i) == -1);
        CHECK((p.hit(150, p.top()+i*p.line()) == Hit{Action::section, -1, groups[i]}));
    }
    p.capacity = 2;
    p.toggleSection(Group::inProgress);
    CHECK(p.rows == std::vector<int>({0,2}) && p.lines() == 7);
    CHECK(p.first == 1 && p.hit(35, p.top()+p.line()).action == Action::check);
    p.capacity = 1;
    p.reveal(0);
    CHECK(p.first == 2 && p.hit(35, p.top()+5).action == Action::check);
    for (int width : {360, 519, 520, 640, 1000}) {
        p.width = width;
        int y = p.bottom()+30;
        CHECK(p.hit(35,y).action == Action::add);
        CHECK(p.hit(p.spinnerLeft()+15,y).action == Action::previous);
        CHECK(p.hit(p.spinnerLeft()+p.spinnerWidth()/2,y).action == Action::workspace);
        CHECK(p.hit(p.spinnerLeft()+p.spinnerWidth()-15,y).action == Action::next);
        CHECK(p.hit(width-70,y).action == Action::header);
        CHECK(p.hit(width-35,y).action == Action::restore);
    }
    p=Panel{};
    p.language = Language::simplified;
    p.board().tasks = {{L"整理产品需求与迭代计划", true}, {L"确认设计评审时间", true},
                     {L"完善桌面面板的交互动效"},       {L"测试多显示器与 DPI 缩放"},
                     {L"检查中文输入法候选框的位置"},   {L"整理本周会议记录"},
                     {L"更新 README 和发布说明"},       {L"备份项目文件"}};
    p.width = 640;
    p.capacity = 4;
    p.toggleFold(Group::completed);
    p.sync();
    p.reveal(7);
    CHECK(p.first == 6 && p.hit(34, p.top() + 8).index == 5);
    p.toggleFold(Group::completed);
    p.sync();
    CHECK(p.count() == 6 && p.first == 4 && p.hit(32, p.height() - 30).action == Action::add);
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    CHECK(Gdiplus::GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok);
    {
        Panel sample;
        sample.width = 360;
        sample.theme = {0xe7e9fc, 0x14263a, 0x3264fa, 36, 255};
        sample.language = Language::english;
        sample.board().tasks = {{L"Task 📝 记录 🌸"}};
        sample.sync();
        sample.hot = {Action::check, 0};
        CHECK(sample.line() == 51);
        std::vector<DWORD> pixels(sample.width * sample.height());
        sample.paint(pixels.data(), sample.width, sample.height(), 1);
        CHECK(pixels[12 * sample.width + 120] == 0xffe7e9fc);
        // The logo keeps its brand colors while the hovered checkbox follows the theme.
        CHECK(pixels[30 * sample.width + 31] == 0xff094739);
        CHECK(pixels[30 * sample.width + 39] == 0xff20cb9c);
        CHECK(pixels[(sample.rowY(0) + sample.line() / 2) * sample.width + 22] == 0xff3264fa);
        CHECK(std::find(pixels.begin(), pixels.end(), 0xff14263a) != pixels.end());
        sample.theme.opacity = 1;
        sample.paint(pixels.data(), sample.width, sample.height(), 1);
        CHECK((pixels[12 * sample.width + 120] >> 24) == 1);
        sample.paintEdge(pixels.data(), 5, 240, 1);
        CHECK(pixels[120 * 5 + 2] == (0xff000000 | sample.theme.accent));
        CHECK((pixels[20 * 5 + 2] >> 24) > 0);
        sample.paintEdge(pixels.data(), 480, 10, 2);
        CHECK(pixels[5 * 480 + 240] == (0xff000000 | sample.theme.accent));
        for (int thickness : {1, 2, 3}) {
            sample.paintEdge(pixels.data(), thickness, 101, 1.25f);
            CHECK((pixels[0] >> 24) == 150 && pixels[50 * thickness] == (0xff000000 | sample.theme.accent));
            sample.paintEdge(pixels.data(), 101, thickness, 1.5f);
            CHECK((pixels[100] >> 24) == 150 && pixels[50] == (0xff000000 | sample.theme.accent));
        }
    }
    if (argc > 1 && std::wstring(argv[1]) == L"--preview") {
        for (auto lang : {Language::simplified, Language::english}) {
            Panel sample;
            sample.width = 524;
            sample.theme.font = 24;
            sample.theme.opacity = 255;
            sample.language = lang;
            sample.collapsed = 0;
            bool zh = lang == Language::simplified;
            sample.spaces.boards.resize(2);
            sample.board().name = zh ? L"春季发布" : L"Spring launch";
            sample.board().tasks = {
                {zh ? L"确认首页交互稿" : L"Review the home screen", false, false, true},
                {zh ? L"整理用户访谈纪要" : L"Summarize user interviews"},
                {zh ? L"试试新的主题配色" : L"Try a new color palette", false, true},
                {zh ? L"确定上线日期" : L"Set a launch date", true},
                {zh ? L"给测试用户发邀请" : L"Invite beta testers", true},
                {zh ? L"拍摄产品演示视频" : L"Record the product demo", true}
            };
            sample.sync();
            int w = sample.width * 2, h = sample.height() * 2;
            std::vector<BYTE> pixels(w * h * 4);
            sample.paint(pixels.data(), w, h, 2);
            Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, pixels.data());
            CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
            CHECK(bmp.Save(zh ? L"preview.png" : L"docs/windows-en.png", &png) == Gdiplus::Ok);
        }
    }
    Gdiplus::GdiplusShutdown(token);
    if (argc > 1 && std::wstring(argv[1]) == L"--check-import") {
        auto tmp = dir;
        CHECK(fs::create_directory(tmp));
        Store imported{tmp / "test.json", {}};
        auto copy = imported.open(legacyDirectory()).current();
        auto pending = std::count_if(copy.tasks.begin(), copy.tasks.end(), [](const Task &t) { return !t.done; });
        std::cout << "tasks " << copy.tasks.size() << " pending " << pending << " trash "
                  << copy.trash.size() << std::endl;
        CHECK(imported.reload().current().tasks.size() == copy.tasks.size());
        fs::remove_all(tmp);
    }
}
