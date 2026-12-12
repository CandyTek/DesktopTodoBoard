#include "panel.h"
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

int wmain(int argc, wchar_t **argv) {
    auto dir = fs::temp_directory_path() / (L"BoardTests-" + std::to_wstring(GetCurrentProcessId()));
    CHECK(fs::create_directory(dir));
    std::ofstream(dir / "tasks.txt", std::ios::binary) << "\r\n\xb2\xe2\xca\xd4|x||\r\nitem|||\r\n";
    std::ofstream(dir / "trash.txt") << "旧任务\n";
    Store store{dir / "board.md", {}};
    auto b = store.open(dir);
    CHECK(b.tasks.size() == 2 && b.tasks[0].text == L"测试" && b.tasks[0].done && !b.tasks[1].done);
    CHECK(b.trash.size() == 1 && b.trash.front().text == L"旧任务");
    b.restore();
    b.move(2, 1);
    b.toggle(1);
    CHECK(b.tasks[1].text == L"旧任务" && b.visible(true) == std::vector<int>{2});
    b.tasks[1].text += L"\r\n第二行\r\n\r\n## Trash";
    b.erase(1);
    b.tasks.push_back({L"引号 ' \"  | 📝"});
    store.save(b);
    auto loaded = store.open(dir);
    CHECK(loaded.tasks.back().text == b.tasks.back().text && loaded.trash.back().done);
    CHECK(loaded.trash.back().text == b.trash.back().text);
    CHECK(fs::exists(dir / "board.md.bak"));
    std::ofstream(store.path) << "invalid";
    try {
        store.reload();
        CHECK(false);
    } catch (const std::runtime_error &) {
    }
    try {
        store.save(b);
        CHECK(false);
    } catch (const std::runtime_error &) {
    }
    for (int i = 0; i < 24; ++i) {
        b.tasks.push_back({L"a"});
        b.erase(0);
    }
    CHECK(b.trash.size() == 20);
    CHECK(systemLanguage(0x0804) == Language::simplified); // Mainland China
    CHECK(systemLanguage(0x1004) == Language::simplified); // Singapore
    CHECK(systemLanguage(0x0404) == Language::traditional); // Taiwan
    CHECK(systemLanguage(0x0c04) == Language::traditional); // Hong Kong
    CHECK(systemLanguage(0x1404) == Language::traditional); // Macao
    CHECK(systemLanguage(0x0409) == Language::english);
    CHECK(systemLanguage(0x040c) == Language::english);
    auto ini = dir / L"settings.ini";
    std::ofstream(ini) << "[Panel]\nFont=18\nOpacity=140\n";
    Preferences prefs;
    prefs.loadPreferences(ini);
    CHECK(prefs.language == Language::system && prefs.theme.background == 0x0c1018);
    CHECK(prefs.theme.font == 18 && prefs.theme.opacity == 140);
    prefs.language = Language::traditional;
    prefs.theme = {0x123456, 0, 0xff2222, 35, 255};
    CHECK(prefs.savePreferences(ini));
    Preferences restored;
    restored.loadPreferences(ini);
    CHECK(restored.language == Language::traditional && std::wstring(restored.tr(label::add)) == L"新增待辦");
    CHECK(Theme::colorRef(restored.theme.background) == RGB(0x12, 0x34, 0x56));
    CHECK(restored.theme.foreground == 0 && restored.theme.accent == 0xff2222);
    CHECK(restored.theme.font == 35 && restored.theme.opacity == 255);
    std::ofstream(ini) << "[Panel]\nFont=999\nOpacity=0\nAccent=16777216\nLanguage=100\n";
    restored.loadPreferences(ini);
    CHECK(restored.theme.font == Theme::maxFont && restored.theme.opacity == 1);
    CHECK(restored.theme.accent == Theme{}.accent && restored.language == Language::system);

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
    p.board.tasks = {{L"一\r\n二"}, {L"完成", true}, {L"三"}};
    p.sync();
    CHECK(p.confirmDelete && p.buttons()==1 && p.rows==std::vector<int>({1,0,2}));
    CHECK(p.lines()==4 && p.hit(100,p.top()+2*p.line()).index==1);
    CHECK(!p.sameGroup(0,1) && p.sameGroup(1,2));
    CHECK(p.hit(936, p.top()+5).action==Action::row);
    p.showEdit=true;
    CHECK(p.hit(936,p.top()+5).action==Action::edit);
    p.showEdit=false;
    p.showArrows=true;
    CHECK(p.hit(936,p.top()+p.line()+5).action==Action::down);
    p.raise=false;
    p.sync();
    CHECK(p.rows.front()==0 && p.sameGroup(0,1));
    p=Panel{};
    p.language = Language::simplified;
    p.board.tasks = {{L"整理产品需求与迭代计划", true}, {L"确认设计评审时间", true},
                     {L"完善桌面面板的交互动效"},       {L"测试多显示器与 DPI 缩放"},
                     {L"检查中文输入法候选框的位置"},   {L"整理本周会议记录"},
                     {L"更新 README 和发布说明"},       {L"备份项目文件"}};
    p.width = 640;
    p.capacity = 4;
    p.sync();
    p.reveal(6);
    CHECK(p.first == 3 && p.hit(34, p.top() + 8).index == 3);
    p.hideDone = true;
    p.sync();
    CHECK(p.count() == 6 && p.first == 2 && p.hit(32, p.height() - 30).action == Action::add);
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    CHECK(Gdiplus::GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok);
    {
        Panel sample;
        sample.width = 360;
        sample.theme = {0xe7e9fc, 0x14263a, 0x3264fa, 36, 255};
        sample.language = Language::english;
        sample.board.tasks = {{L"Task"}};
        sample.sync();
        CHECK(sample.line() == 51);
        std::vector<DWORD> pixels(sample.width * sample.height());
        sample.paint(pixels.data(), sample.width, sample.height(), 1);
        CHECK(pixels[12 * sample.width + 120] == 0xffe7e9fc);
        CHECK(pixels[24 * sample.width + 35] == 0xff3264fa);
        CHECK(std::find(pixels.begin(), pixels.end(), 0xff14263a) != pixels.end());
        sample.theme.opacity = 1;
        sample.paint(pixels.data(), sample.width, sample.height(), 1);
        CHECK((pixels[12 * sample.width + 120] >> 24) == 1);
    }
    if (argc > 1 && std::wstring(argv[1]) == L"--preview") {
        p.hideDone = false;
        p.capacity = 20;
        p.selected = -1;
        p.sync();
        p.board.tasks[3].text += L"\r\n检查不同分辨率下的显示效果";
        p.sync();
        p.hot = {Action::row, 3};
        {
            int w = p.width, h = p.height();
            std::vector<BYTE> pixels(w * h * 4);
            p.paint(pixels.data(), w, h, 1);
            Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, pixels.data());
            CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
            CHECK(bmp.Save(L"preview.png", &png) == Gdiplus::Ok);
        }
    }
    Gdiplus::GdiplusShutdown(token);
    if (argc > 1 && std::wstring(argv[1]) == L"--check-import") {
        auto tmp = dir;
        CHECK(fs::create_directory(tmp));
        Store imported{tmp / "test.md", {}};
        auto copy = imported.open(legacyDirectory());
        std::cout << "tasks " << copy.tasks.size() << " pending " << copy.visible(true).size() << " trash "
                  << copy.trash.size() << std::endl;
        CHECK(imported.reload().tasks.size() == copy.tasks.size());
        fs::remove_all(tmp);
    }
}
