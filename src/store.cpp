#include "store.h"
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <nlohmann/json.hpp>

using namespace std;
using Json = nlohmann::ordered_json;
namespace {
fs::path folder(REFKNOWNFOLDERID id) {
    PWSTR raw = nullptr;
    if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &raw)))
        throw runtime_error("folder");
    fs::path dir(raw);
    CoTaskMemFree(raw);
    return dir;
}

} // namespace

string readFile(const fs::path &path) {
    ifstream f(path, ios::binary | ios::ate);
    auto size = f.tellg();
    if (size < 0 || size > 64 * 1024 * 1024)
        throw runtime_error("read");
    string bytes(static_cast<size_t>(size), 0);
    if (!f.seekg(0).read(bytes.data(), size))
        throw runtime_error("read");
    return bytes;
}

namespace {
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

constexpr wchar_t workspaceHeader[] = L"# Workspace: ";
bool validName(const wstring &name) {
    return !name.empty() && name == trim(name) && name.find_first_of(L"\r\n\t") == wstring::npos;
}

Workspaces importMarkdown(const string &data, const wstring &defaultName) {
    wistringstream lines(decode(data, false));
    Workspaces result;
    result.current().name = defaultName;
    set<wstring> names;
    bool trash = false, started = false;
    wstring line;
    while (getline(lines, line)) {
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        auto &items = trash ? result.boards.back().trash : result.boards.back().tasks;
        if (line.compare(0, 2, L"  ") == 0 && !items.empty()) {
            items.back().text += L"\r\n" + line.substr(2);
            continue;
        }
        line = trim(line);
        if (line.empty())
            continue;
        if (line.rfind(workspaceHeader, 0) == 0) {
            auto name = trim(line.substr(std::size(workspaceHeader) - 1));
            if (!validName(name) || !names.insert(name).second)
                throw runtime_error("invalid workspace");
            if (started) result.boards.emplace_back();
            result.boards.back().name = name;
            started = true;
            trash = false;
            continue;
        }
        if (!started) names.insert(defaultName);
        started = true;
        if (line == L"# Todo") continue;
        if (line == L"## Trash") {
            trash = true;
            continue;
        }
        auto marker = line.substr(0, line.find(L' '));
        bool pinned = marker == L"+" || marker == L"+*";
        bool unplanned = marker == L"*" || marker == L"+*";
        size_t check = marker.size() + 2;
        if ((!pinned && !unplanned && marker != L"-") || line.size() <= check + 3 ||
            line.compare(marker.size(), 2, L" [") || line.compare(check + 1, 2, L"] ") ||
            (line[check] != L' ' && line[check] != L'x' && line[check] != L'X'))
            throw runtime_error("format");
        items.push_back({trim(line.substr(check + 3)), line[check] != L' ', unplanned, pinned});
    }
    return result;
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

string serialize(const Workspaces &spaces) {
    Json list = Json::array();
    set<string> ids;
    set<wstring> names;
    auto check = [&](const string &id) {
        if (!validId(id) || !ids.insert(id).second) throw runtime_error("duplicate or invalid id");
    };
    auto pack = [&](const vector<Task> &tasks) {
        Json items = Json::array();
        for (auto &task : tasks) {
            check(task.id);
            auto text = utf8(task.text);
            text.erase(remove(text.begin(), text.end(), '\r'), text.end());
            if (trim(task.text).empty()) throw runtime_error("empty task");
            items.push_back({{"id", task.id}, {"text", text}, {"done", task.done},
                             {"unplanned", task.unplanned}, {"pinned", task.pinned}});
        }
        return items;
    };
    for (auto &b : spaces.boards) {
        check(b.id);
        if (!validName(b.name) || !names.insert(b.name).second) throw runtime_error("invalid workspace");
        list.push_back({{"id", b.id}, {"name", utf8(b.name)}, {"tasks", pack(b.tasks)}, {"trash", pack(b.trash)}});
    }
    if (list.empty()) throw runtime_error("missing workspace");
    return Json{{"version", 1}, {"workspaces", std::move(list)}}.dump(2) + "\n";
}

Workspaces parseJson(const string &bytes, bool &generated) {
    auto doc = Json::parse(bytes, [](int depth, Json::parse_event_t, Json &) {
        if (depth > 12) throw runtime_error("board nesting");
        return true;
    });
    if (doc.at("version") != 1 || !doc.at("workspaces").is_array()) throw runtime_error("board version");
    Workspaces data;
    data.boards.clear();
    auto readId = [&](const Json &entry, string &id) {
        if (!entry.contains("id")) generated = true;
        else id = entry.at("id").get<string>();
    };
    for (auto &entry : doc.at("workspaces")) {
        auto &b = data.boards.emplace_back();
        readId(entry, b.id);
        b.name = wide(entry.at("name").get<string>());
        auto unpack = [&](const Json &items, vector<Task> &tasks) {
            if (!items.is_array()) throw runtime_error("invalid tasks");
            for (auto &item : items) {
                auto &task = tasks.emplace_back();
                readId(item, task.id);
                task.text = taskText(item.at("text").get<string>());
                task.done = item.value("done", false);
                task.unplanned = item.value("unplanned", false);
                task.pinned = item.value("pinned", false);
            }
        };
        unpack(entry.at("tasks"), b.tasks);
        if (entry.contains("trash")) unpack(entry.at("trash"), b.trash);
    }
    serialize(data); // Validate IDs, names and task text before accepting an external edit.
    return data;
}
} // namespace

string utf8(const wstring &s) {
    if (s.empty()) return {};
    if (s.find(L'\0') != wstring::npos) throw runtime_error("binary");
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr);
    if (!n) throw runtime_error("encoding");
    string result(n, 0);
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), result.data(), n, nullptr, nullptr);
    return result;
}

wstring wide(const string &s) {
    return decode(s, false);
}

wstring taskText(const string &s) {
    wstring out;
    for (auto c : wide(s)) {
        if (c == L'\n') out += L"\r\n";
        else if (c != L'\r') out += c;
    }
    return out;
}

bool validId(const string &id) {
    return id.size() == 32 && id.find_first_not_of("0123456789abcdef") == string::npos;
}

string newId() {
    GUID guid{};
    if (FAILED(CoCreateGuid(&guid))) throw runtime_error("create id");
    constexpr char digits[] = "0123456789abcdef";
    string id;
    auto bytes = reinterpret_cast<const unsigned char *>(&guid);
    for (size_t i = 0; i < sizeof(guid); ++i) {
        id += digits[bytes[i] >> 4];
        id += digits[bytes[i] & 15];
    }
    return id;
}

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

Workspaces Store::open(const fs::path &legacy) {
    if (fs::exists(path))
        return reload();
    if (fs::exists(path.parent_path() / "webdav.state"))
        throw runtime_error("missing synchronized board");
    Workspaces data;
    auto &b = data.current();
    b.name = defaultName;
    auto previous = path.parent_path() / "board.md";
    if (fs::exists(previous)) {
        data = importMarkdown(readFile(previous), defaultName);
    } else if (!legacy.empty()) {
        importFile(legacy / L"tasks.txt", b.tasks, false);
        importFile(legacy / L"trash.txt", b.trash, true);
    }
    save(data);
    return data;
}

Workspaces Store::reload() {
    auto bytes = readFile(path);
    bool generated = false;
    auto b = parseJson(bytes, generated);
    snapshot.swap(bytes);
    if (generated) {
        try { save(b); }
        catch (...) {
            snapshot.swap(bytes);
            throw;
        }
    }
    return b;
}

void Store::save(const Workspaces &data) {
    auto bytes = serialize(data);
    bool exists = fs::exists(path);
    if ((exists && readFile(path) != snapshot) || (!exists && !snapshot.empty()))
        throw runtime_error("external edit");
    if (exists && bytes == snapshot) return;
    atomicWrite(path, bytes, true);
    snapshot = std::move(bytes);
}

void atomicWrite(const fs::path &path, const string &bytes, bool backup) {
    if (bytes.size() > 64 * 1024 * 1024) throw runtime_error("size");
    auto tmp = path;
    tmp += L".tmp";
    bool exists = fs::exists(path);
    {
        ofstream f(tmp, ios::binary | ios::trunc);
        f.exceptions(ios::badbit | ios::failbit);
        f.write(bytes.data(), bytes.size());
        f.close();
    }
    if (backup && exists)
        fs::copy_file(path, path.wstring() + L".bak", fs::copy_options::overwrite_existing);
    if (!MoveFileExW(tmp.c_str(), path.c_str(),
                     MOVEFILE_WRITE_THROUGH | (exists ? MOVEFILE_REPLACE_EXISTING : 0)))
        throw runtime_error("replace");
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

int Workspaces::find(const wstring &name) const {
    for (int i = 0; i < size(); ++i)
        if (boards[i].name == name) return i;
    return -1;
}

bool Workspaces::setName(const wstring &name, bool create) {
    auto clean = trim(name);
    int match = find(clean);
    if (!validName(clean) || (match >= 0 && (create || match != active))) return false;
    if (create) {
        boards.emplace_back();
        active = size() - 1;
    }
    current().name = clean;
    return true;
}

void Workspaces::removeCurrent() {
    if (size() == 1) return;
    boards.erase(boards.begin() + active);
    active = min(active, size() - 1);
}

void Workspaces::transfer(int task, int destination) {
    if (destination == active) return;
    auto &tasks = current().tasks;
    boards.at(destination).tasks.push_back(std::move(tasks.at(task)));
    tasks.erase(tasks.begin() + task);
}
