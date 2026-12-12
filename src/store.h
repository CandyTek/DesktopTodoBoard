#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;
enum class Group { pinned, inProgress, unplanned, completed };
inline constexpr Group groups[] = {Group::pinned, Group::inProgress, Group::unplanned, Group::completed};
struct Task {
    std::wstring text;
    bool done = false;
    bool unplanned = false; // Retained while completed, including in the trash.
    bool pinned = false;
    Group group() const {
        if (done) return Group::completed;
        if (pinned) return Group::pinned;
        return unplanned ? Group::unplanned : Group::inProgress;
    }
};
struct Board {
    std::wstring name = L"Default";
    std::vector<Task> tasks, trash;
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
