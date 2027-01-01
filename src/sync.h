#pragma once
#include "store.h"
#include <cstdint>
#include <map>
#include <stdexcept>

namespace syncboard {
constexpr size_t maxBlock = 32 * 1024 * 1024;
constexpr size_t maxParts = 32;
constexpr int64_t step = 1048576;
constexpr int64_t rankLimit = 9000000000000000LL;

struct Row {
    std::string parent; // "-" for a workspace, otherwise the workspace ID
    int64_t rank{};
    int flags{}; // done = 1, unplanned = 2, pinned = 4, trash = 8
    std::string text;
    bool space() const { return parent == "-"; }
    bool operator==(const Row &b) const {
        return parent == b.parent && rank == b.rank && flags == b.flags && text == b.text;
    }
};
using Rows = std::map<std::string, Row>;
using Parts = std::vector<std::string>;
struct State {
    std::string tag;
    Parts parts;
    Rows rows;
};
struct Reply {
    int code{};
    std::string body, tag;
};
struct Error : std::runtime_error {
    int code;
    explicit Error(int status) : std::runtime_error("WebDAV"), code(status) {}
};
struct Transport {
    virtual ~Transport() = default;
    virtual Reply request(const std::string &method, const std::string &path, const std::string &body = {},
                          const std::string &condition = {}) = 0;
};
Rows fromBoard(const Workspaces &data, const Rows &base);
Workspaces toBoard(const Rows &rows, const Board &active);
Rows merge(const Rows &base, Rows local, const Rows &remote);
Rows rebase(const Rows &sent, const Rows &now, const Rows &published, bool first);
std::string changes(const Rows &before, const Rows &after);
void applyBlock(Rows &rows, const std::string &block);
std::string manifest(const Parts &parts);
Parts parseManifest(const std::string &s);
void validate(const Rows &rows);
State exchange(Transport &http, const State &cache, const Rows &local);
} // namespace syncboard
