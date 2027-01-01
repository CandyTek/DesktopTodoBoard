#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;
bool validId(const std::string &id);
std::string newId();
enum class Group { pinned, inProgress, unplanned, completed };
inline constexpr Group groups[] = {Group::pinned, Group::inProgress, Group::unplanned, Group::completed};
struct Task {
    std::wstring text;
    bool done = false;
    bool unplanned = false; // Retained while completed, including in the trash.
    bool pinned = false;
    std::string id = newId();
    Group group() const {
        if (done) return Group::completed;
        if (pinned) return Group::pinned;
        return unplanned ? Group::unplanned : Group::inProgress;
    }
};
struct Board {
    std::wstring name = L"Default";
    std::vector<Task> tasks, trash;
    std::string id = newId();
    void erase(int index);
    void restore();
    void move(int from, int to);
    void toggle(int index);
};

struct Workspaces {
    std::vector<Board> boards{1};
    int active = 0;
    int size() const { return int(boards.size()); }
    Board &current() { return boards.at(active); }
    const Board &current() const { return boards.at(active); }
    int find(const std::wstring &name) const;
    bool setName(const std::wstring &name, bool create);
    void removeCurrent();
    void transfer(int task, int destination);
};

struct Store {
    fs::path path;
    std::string snapshot;
    std::wstring defaultName = L"Default";
    Workspaces open(const fs::path &legacy);
    Workspaces reload();
    void save(const Workspaces &data);
};
fs::path dataDirectory();
fs::path legacyDirectory();
std::wstring trim(const std::wstring &s);
std::string utf8(const std::wstring &s);
std::wstring wide(const std::string &s);
std::wstring taskText(const std::string &s);
std::string readFile(const fs::path &path);
void atomicWrite(const fs::path &path, const std::string &bytes, bool backup = false);
