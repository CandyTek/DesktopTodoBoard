#include "store.h"
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

using namespace std;
namespace {
fs::path folder(REFKNOWNFOLDERID id) {
    PWSTR raw = nullptr;
    if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &raw)))
        throw runtime_error("folder");
    fs::path dir(raw);
    CoTaskMemFree(raw);
    return dir;
}

string readFile(const fs::path &path) {
    ifstream f(path, ios::binary | ios::ate);
    auto size = f.tellg();
    if (size < 0 || size > 16 * 1024 * 1024)
        throw runtime_error("read");
    string bytes(static_cast<size_t>(size), 0);
    if (!f.seekg(0).read(bytes.data(), size))
        throw runtime_error("read");
    return bytes;
}

wstring decode(string bytes, bool legacy) {
    if (bytes.compare(0, 3, "\xef\xbb\xbf") == 0)
        bytes.erase(0, 3);
    if (bytes.empty())
        return {};
    if (bytes.find('\0') != string::npos)
        throw runtime_error("binary");
    for (UINT cp : {CP_UTF8, 936}) {
        int size = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, bytes.data(), int(bytes.size()), nullptr, 0);
        if (size) {
            wstring result(size, 0);
            MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, bytes.data(), int(bytes.size()), result.data(),
                                size);
            return result;
        }
        if (!legacy)
            break;
    }
    throw runtime_error("encoding");
}

string serialize(const Board &b) {
    wstring s = L"# Todo\r\n";
    auto append = [&](const vector<Task> &items) {
        for (auto &t : items) {
            if (trim(t.text).empty())
                throw runtime_error("invalid task");
            s += t.done ? L"- [x] " : L"- [ ] ";
            for (auto ch : t.text) {
                if (ch == L'\n') s += L"\r\n  ";
                else if (ch != L'\r') s += ch;
            }
            s += L"\r\n";
        }
    };
    append(b.tasks);
    s += L"\r\n## Trash\r\n";
    append(b.trash);
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0, nullptr,
                                nullptr);
    if (!n || n > 16 * 1024 * 1024)
        throw runtime_error("size");
    string result(n, 0);
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), result.data(), n, nullptr,
                        nullptr);
    return result;
}

Board parse(const string &data) {
    wistringstream lines(decode(data, false));
    Board b;
    bool trash = false;
    wstring line;
    while (getline(lines, line)) {
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        auto &items = trash ? b.trash : b.tasks;
        if (line.compare(0, 2, L"  ") == 0 && !items.empty()) {
            items.back().text += L"\r\n" + line.substr(2);
            continue;
        }
        line = trim(line);
        if (line.empty() || line == L"# Todo")
            continue;
        if (line == L"## Trash") {
            trash = true;
            continue;
        }
        if (line.size() <= 6 ||
            (line.compare(0, 6, L"- [x] ") && line.compare(0, 6, L"- [ ] ") && line.compare(0, 6, L"- [X] ")))
            throw runtime_error("format");
        (trash ? b.trash : b.tasks).push_back({trim(line.substr(6)), line[3] != L' '});
    }
    return b;
}

void importFile(const fs::path &path, vector<Task> &items, bool trash) {
    if (!fs::exists(path))
        return;
    wistringstream lines(decode(readFile(path), true));
    wstring line;
    while (getline(lines, line)) {
        const auto delim = trash ? wstring::npos : line.find(L'|');
        auto name = trim(line.substr(0, delim));
        if (!name.empty())
            items.push_back({name, delim != wstring::npos && line[delim + 1] == L'x'});
    }
}
} // namespace

wstring trim(const wstring &s) {
    auto i = s.find_first_not_of(L" \t\r\n");
    return i == wstring::npos ? L"" : s.substr(i, s.find_last_not_of(L" \t\r\n") - i + 1);
}

fs::path dataDirectory() {
    return folder(FOLDERID_LocalAppData) / L"DesktopTodoBoard";
}
fs::path legacyDirectory() {
    return folder(FOLDERID_Documents) / L"Rainmeter\\Skins\\rainmeter-todo\\todo";
}

Board Store::open(const fs::path &legacy) {
    if (fs::exists(path))
        return reload();
    Board b;
    if (!legacy.empty()) {
        importFile(legacy / L"tasks.txt", b.tasks, false);
        importFile(legacy / L"trash.txt", b.trash, true);
    }
    save(b);
    return b;
}

Board Store::reload() {
    auto bytes = readFile(path);
    auto b = parse(bytes);
    snapshot = std::move(bytes);
    return b;
}

void Store::save(const Board &board) {
    auto bytes = serialize(board);
    auto tmp = path;
    tmp += L".tmp";
    bool exists = fs::exists(path);
    if ((exists && readFile(path) != snapshot) || (!exists && !snapshot.empty()))
        throw runtime_error("external edit");
    {
        ofstream f(tmp, ios::binary | ios::trunc);
        f.exceptions(ios::badbit | ios::failbit);
        f.write(bytes.data(), bytes.size());
        f.close();
    }
    if (exists)
        fs::copy_file(path, path.wstring() + L".bak", fs::copy_options::overwrite_existing);
    if (!MoveFileExW(tmp.c_str(), path.c_str(),
                     MOVEFILE_WRITE_THROUGH | (exists ? MOVEFILE_REPLACE_EXISTING : 0)))
        throw runtime_error("replace");
    snapshot = std::move(bytes);
}

void Board::erase(int index) {
    trash.push_back(tasks.at(index));
    if (trash.size() > 20)
        trash.erase(trash.begin());
    tasks.erase(tasks.begin() + index);
}

void Board::restore() {
    if (trash.empty())
        return;
    tasks.push_back(trash.back());
    trash.pop_back();
}

void Board::move(int from, int to) {
    if (from == to)
        return;
    auto task = std::move(tasks.at(from));
    tasks.erase(tasks.begin() + from);
    tasks.insert(tasks.begin() + to, std::move(task));
}

void Board::toggle(int index) {
    auto &t = tasks.at(index);
    t.done = !t.done;
}

vector<int> Board::visible(bool hideDone) const {
    vector<int> result;
    for (int i = 0; i < int(tasks.size()); ++i)
        if (!hideDone || !tasks[i].done)
            result.push_back(i);
    return result;
}
