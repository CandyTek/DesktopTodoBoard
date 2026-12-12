#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;
struct Task {
    std::wstring text;
    bool done = false;
};
struct Board {
    std::vector<Task> tasks, trash;
    void erase(int index);
    void restore();
    void move(int from, int to);
    void toggle(int index);
    std::vector<int> visible(bool hideDone) const;
};

struct Store {
    fs::path path;
    std::string snapshot;
    Board open(const fs::path &legacy);
    Board reload();
    void save(const Board &board);
};
fs::path dataDirectory();
fs::path legacyDirectory();
std::wstring trim(const std::wstring &s);
