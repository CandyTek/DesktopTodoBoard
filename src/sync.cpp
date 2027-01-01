#include "sync.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <set>
#include <sstream>
#include <tuple>

using namespace std;
namespace syncboard {
namespace {
using Json = nlohmann::json;
void require(bool ok) {
    if (!ok) throw runtime_error("invalid sync data");
}

const Row *findRow(const Rows &rows, const string &id) {
    auto it = rows.find(id);
    return it == rows.end() ? nullptr : &it->second;
}

vector<string> ordered(const Rows &rows) {
    vector<string> ids;
    for (auto &[id, row] : rows) ids.push_back(id);
    sort(ids.begin(), ids.end(), [&](const string &a, const string &b) {
        return make_pair(rows.at(a).rank, a) < make_pair(rows.at(b).rank, b);
    });
    return ids;
}

// Preserve existing positions across inserts and moves. Only the affected run
// gets new ranks unless a densely edited gap has run out of integer positions.
void rankList(const vector<string> &ids, Rows &rows, const Rows &base) {
    if (ids.empty()) return;
    vector<size_t> tails, previous(ids.size(), ids.size());
    for (size_t i = 0; i < ids.size(); ++i) {
        auto old = findRow(base, ids[i]);
        auto &row = rows.at(ids[i]);
        if (!old || old->parent != row.parent || ((row.flags ^ old->flags) & 8)) continue;
        row.rank = old->rank;
        auto pos = lower_bound(tails.begin(), tails.end(), row.rank, [&](size_t j, int64_t value) {
            return rows.at(ids[j]).rank < value;
        });
        if (pos != tails.begin()) previous[i] = *(pos - 1);
        if (pos == tails.end()) tails.push_back(i);
        else *pos = i;
    }
    vector<bool> keep(ids.size());
    if (!tails.empty())
        for (size_t i = tails.back(); i < ids.size(); i = previous[i]) keep[i] = true;
    for (size_t i = 0; i < ids.size();) {
        if (keep[i]) {
            ++i;
            continue;
        }
        size_t end = i;
        while (end < ids.size() && !keep[end]) ++end;
        auto n = int64_t(end - i);
        int64_t start = i ? rows.at(ids[i - 1]).rank : 0, gap = step;
        if (end < ids.size()) {
            auto right = rows.at(ids[end]).rank;
            if (i) gap = (right - start) / (n + 1);
            else start = right - step * (n + 1);
        }
        if (!gap || start < -rankLimit || start + gap * n > rankLimit) {
            for (size_t j = 0; j < ids.size(); ++j) rows.at(ids[j]).rank = int64_t(j + 1) * step;
            return;
        }
        for (; i < end; ++i) rows.at(ids[i]).rank = (start += gap);
    }
}

bool emptyDefault(const Rows &rows) {
    if (rows.size() != 1) return false;
    auto &s = rows.begin()->second.text;
    return s == "默认工作区" || s == "預設工作區" || s == "Default";
}

// A second device may have imported the same legacy file. Match copies once,
// by workspace and by occurrence, without conflating identical tasks later.
using IdMap = map<string, string>;
IdMap firstIds(const Rows &local, const Rows &remote) {
    IdMap names, ids;
    using Key = tuple<string, int, string>;
    map<Key, vector<string>> existing;
    for (auto &id : ordered(remote)) {
        auto &r = remote.at(id);
        if (r.space()) {
            names[r.text] = id;
            if (emptyDefault(local) && !remote.count(local.begin()->first)) return {{local.begin()->first, id}};
        } else if (!local.count(id)) existing[{r.parent, r.flags, r.text}].push_back(id);
    }
    for (auto &[id, r] : local) {
        if (r.space() && !remote.count(id) && names.count(r.text)) ids[id] = names.at(r.text);
    }
    auto order = ordered(local);
    for (auto it = order.rbegin(); it != order.rend(); ++it) {
        auto &r = local.at(*it);
        if (r.space() || remote.count(*it)) continue;
        auto parent = ids.count(r.parent) ? ids.at(r.parent) : r.parent;
        auto &matches = existing[{parent, r.flags, r.text}];
        if (!matches.empty()) {
            ids[*it] = matches.back();
            matches.pop_back();
        }
    }
    return ids;
}

Rows remap(const Rows &local, const IdMap &ids) {
    Rows linked;
    for (auto &[id, r] : local) {
        auto &next = linked[ids.count(id) ? ids.at(id) : id];
        next = r;
        if (ids.count(r.parent)) next.parent = ids.at(r.parent);
    }
    return linked;
}

void normalize(Rows &rows) {
    set<string> names;
    map<string, vector<string>> trash;
    for (auto &id : ordered(rows)) {
        auto &r = rows.at(id);
        if (r.space()) {
            string name = r.text;
            for (int n = 2; !names.insert(r.text).second; ++n) r.text = name + " (" + to_string(n) + ")";
        } else if (!rows.count(r.parent)) {
            rows.erase(id); // The workspace was deleted on another device.
        } else if (r.flags & 8) trash[r.parent].push_back(id);
    }
    for (auto &[parent, ids] : trash)
        for (size_t i = 20; i < ids.size(); ++i) rows.erase(ids[i - 20]);
    validate(rows);
}

void expect(const Reply &r) {
    if (r.code != 200 && r.code != 201 && r.code != 204) throw Error(r.code);
}

string folder(const Parts &parts) { return "dtb-" + parts.at(0) + "/"; }
string path(const Parts &parts, size_t i) {
    return folder(parts) + (i ? parts.at(i) + ".json" : "base.json");
}

// Offsets on the wire are UTF-8 bytes. Never cut between continuation bytes,
// even when two different characters share some of their encoding.
bool boundary(const string &text, size_t pos) {
    return pos == text.size() || (static_cast<unsigned char>(text.at(pos)) & 0xc0) != 0x80;
}

bool splice(Json &entry, const string &before, const string &after) {
    if (after.size() < 128) return false;
    const auto n = min(before.size(), after.size());
    size_t left = 0, right = 0;
    while (left < n && before[left] == after[left]) ++left;
    while (left && !boundary(before, left)) --left;
    while (right < n - left && before[before.size() - right - 1] == after[after.size() - right - 1]) ++right;
    while (right && !boundary(before, before.size() - right)) --right;
    if (left + right < 80) return false;
    entry.push_back(left);
    entry.push_back(before.size() - left - right);
    entry.push_back(after.substr(left, after.size() - left - right));
    return true;
}

void removeOwned(Transport &http, const string &name) {
    try {
        http.request("DELETE", name);
    } catch (const exception &) {
        // Cleanup cannot roll back a successfully published change.
    }
}
} // namespace

Rows fromBoard(const Workspaces &data, const Rows &base) {
    Rows rows;
    vector<string> spaces;
    for (auto &b : data.boards) {
        spaces.push_back(b.id);
        require(rows.emplace(b.id, Row{"-", 0, 0, utf8(b.name)}).second);
        auto append = [&](const vector<Task> &tasks, int flag) {
            vector<string> ids;
            for (auto &task : tasks) {
                string text = utf8(task.text);
                text.erase(remove(text.begin(), text.end(), '\r'), text.end());
                int flags = flag | int(task.done) | (task.unplanned ? 2 : 0) | (task.pinned ? 4 : 0);
                ids.push_back(task.id);
                require(rows.emplace(task.id, Row{b.id, 0, flags, std::move(text)}).second);
            }
            rankList(ids, rows, base);
        };
        append(b.tasks, 0);
        append(b.trash, 8);
    }
    rankList(spaces, rows, base);
    validate(rows);
    return rows;
}

Workspaces toBoard(const Rows &rows, const Board &active) {
    validate(rows);
    Workspaces out;
    out.boards.clear();
    map<string, int> index;
    auto ids = ordered(rows);
    for (auto &id : ids) {
        auto &row = rows.at(id);
        if (!row.space()) continue;
        index[id] = out.size();
        auto &board = out.boards.emplace_back();
        board.name = wide(row.text);
        board.id = id;
    }
    for (auto &id : ids) {
        auto &r = rows.at(id);
        if (r.space()) continue;
        auto &b = out.boards.at(index.at(r.parent));
        (r.flags & 8 ? b.trash : b.tasks).push_back(
            {taskText(r.text), bool(r.flags & 1), bool(r.flags & 2), bool(r.flags & 4), id});
    }
    out.active = index.count(active.id) ? index.at(active.id) : max(0, out.find(active.name));
    return out;
}

void validate(const Rows &rows) {
    require(!rows.empty() && rows.size() <= 100000);
    set<string> names;
    size_t content = 0;
    for (auto &[id, row] : rows) {
        require(validId(id) && row.rank >= -rankLimit && row.rank <= rankLimit && row.flags >= 0 && row.flags <= 15);
        content += row.text.size();
        require(content <= maxBlock && !row.text.empty() && row.text.find_first_not_of(" \t\r\n") != string::npos &&
                row.text.find('\0') == string::npos && row.text.find('\r') == string::npos);
        if (row.space()) {
            require(!row.flags && row.text.front() != ' ' && row.text.back() != ' ' &&
                    row.text.find_first_of("\t\n") == string::npos && names.insert(row.text).second);
        } else require(rows.count(row.parent) && rows.at(row.parent).space());
    }
    require(!names.empty());
}

Rows merge(const Rows &base, Rows local, const Rows &remote) {
    if (remote.empty()) return local;
    if (base.empty()) {
        if (emptyDefault(local)) return remote;
        auto ids = firstIds(local, remote);
        local = remap(local, ids);
        for (auto &[original, linked] : ids) local[linked] = remote.at(linked);
    }
    Rows result = remote;
    for (auto &[id, old] : base)
        if (!local.count(id)) result.erase(id);
    for (auto &[id, here] : local) {
        auto old = findRow(base, id), there = findRow(remote, id);
        if (!there) {
            if (!old) result[id] = here;
            continue;
        }
        require(here.space() == there->space() && (!old || old->space() == here.space()));
        if (here == *there || (old && here == *old)) continue;
        auto &out = result.at(id);
        if (old && *old == *there) {
            out = here;
            continue;
        }
        if (!old || here.parent != old->parent) out.parent = here.parent;
        if (!old || here.rank != old->rank) out.rank = here.rank;
        int changed = old ? here.flags ^ old->flags : here.flags;
        out.flags = (out.flags & ~changed) | (here.flags & changed);
        if (here.text != there->text && (!old || here.text != old->text)) {
            if (!here.space() && (!old || there->text != old->text)) {
                // Preserve both independently edited texts, even after a lost response.
                auto copy = out;
                copy.text = here.text;
                if (none_of(result.begin(), result.end(), [&](auto &item) { return item.second == copy; }))
                    result.emplace(newId(), std::move(copy));
            } else out.text = here.text;
        }
    }
    if (none_of(result.begin(), result.end(), [](auto &entry) { return entry.second.space(); })) {
        // Two devices removed opposite workspaces. Keep an empty workspace.
        for (auto &id : ordered(remote))
            if (remote.at(id).space()) { result[id] = remote.at(id); break; }
    }
    normalize(result);
    return result;
}

Rows rebase(const Rows &sent, const Rows &now, const Rows &published, bool first) {
    if (now == sent) return published;
    if (!first) return merge(sent, now, published);
    // First sync can replace local IDs. Reparent any work entered while the
    // network request was in flight before checking for remote deletions.
    auto ids = firstIds(sent, published);
    return merge(remap(sent, ids), remap(now, ids), published);
}

string changes(const Rows &before, const Rows &after) {
    Json doc{{"v", 1}};
    for (auto &[id, row] : after) {
        auto old = findRow(before, id);
        if (old && row == *old) continue;
        auto statement = Json::array({id, row.flags});
        if (!old || (row.text != old->text && !splice(statement, old->text, row.text))) {
            doc["put"].push_back(Json::array({id, row.parent, row.rank, row.flags, row.text}));
        } else {
            if (row.rank != old->rank || row.parent != old->parent) statement.push_back(row.rank);
            if (row.parent != old->parent) statement.push_back(row.parent);
            doc[row.text == old->text ? "edit" : "splice"].push_back(std::move(statement));
        }
    }
    for (auto &[id, row] : before)
        if (!after.count(id)) doc["remove"].push_back(id);
    if (doc.size() == 1) return {};
    auto body = doc.dump();
    require(body.size() <= maxBlock);
    return body;
}

void applyBlock(Rows &rows, const string &block) {
    require(block.size() <= maxBlock);
    auto doc = Json::parse(block, [](int depth, Json::parse_event_t, Json &) {
        require(depth < 8);
        return true;
    });
    require(doc.at("v").is_number_integer() && doc.at("v") == 1);
    for (auto it = doc.begin(); it != doc.end(); ++it)
        require(it.key() == "v" || ((it.key() == "put" || it.key() == "edit" ||
                                    it.key() == "remove" || it.key() == "splice") &&
                                    it->is_array()));
    auto rank = [](const Json &value) {
        require(value.is_number_integer() && value >= -rankLimit && value <= rankLimit);
        return value.get<int64_t>();
    };
    auto flags = [](const Json &value) {
        require(value.is_number_integer() && value >= 0 && value <= 15);
        return value.get<int>();
    };
    set<string> touched;
    for (auto &item : doc["remove"]) {
        string id = item.get<string>();
        require(validId(id) && touched.insert(id).second && rows.erase(id) == 1);
    }
    for (auto &item : doc["put"]) {
        require(item.is_array() && item.size() == 5);
        auto id = item.at(0).get<string>();
        require(validId(id) && touched.insert(id).second);
        rows[id] = {item.at(1).get<string>(), rank(item.at(2)), flags(item.at(3)), item.at(4).get<string>()};
    }
    for (bool text : {false, true}) {
        size_t fixed = text ? 5 : 2;
        for (auto &item : doc[text ? "splice" : "edit"]) {
            require(item.is_array() && item.size() >= fixed && item.size() <= fixed + 2);
            auto id = item.at(0).get<string>();
            require(rows.count(id) && touched.insert(id).second);
            auto &row = rows.at(id);
            row.flags = flags(item.at(1));
            if (text) {
                require(item.at(2).is_number_unsigned() && item.at(3).is_number_unsigned());
                auto begin = item.at(2).get<uint64_t>(), count = item.at(3).get<uint64_t>();
                require(begin <= row.text.size() && count <= row.text.size() - begin &&
                        boundary(row.text, begin) && boundary(row.text, begin + count));
                row.text.replace(begin, count, item.at(4).get<string>());
            }
            if (item.size() > fixed) row.rank = rank(item.at(fixed));
            if (item.size() == fixed + 2) row.parent = item.at(fixed + 1).get<string>();
        }
    }
    require(!touched.empty());
    validate(rows);
}

string manifest(const Parts &parts) {
    string text = "DTB1";
    for (auto &id : parts) text += " " + id;
    return text + "\n";
}

Parts parseManifest(const string &s) {
    require(s.size() <= 2048);
    istringstream input(s);
    string id;
    input >> id;
    require(id == "DTB1");
    Parts parts;
    set<string> unique;
    while (input >> id) {
        require(validId(id) && unique.insert(id).second && parts.size() < maxParts);
        parts.push_back(id);
    }
    require(!parts.empty() && manifest(parts) == s);
    return parts;
}

State exchange(Transport &http, const State &cache, const Rows &local) {
    validate(local);
    const string head = "head.dtb";
    for (int attempt = 0; attempt < 4; ++attempt) {
        auto response = http.request("GET", head, {}, attempt ? "" : cache.tag);
        State current;
        if (response.code == 404 || response.code == 409) {
            if (!cache.parts.empty()) throw Error(response.code); // Don't recreate a missing remote history.
            auto dir = http.request("MKCOL", "");
            if (dir.code != 405) expect(dir);
            // Nutstore uses 409 for a missing top-level collection. Check again
            // after creation because another client may already have published.
            if (response.code == 409) response = http.request("GET", head);
        }
        bool first = response.code == 404;
        if (response.code == 304) {
            require(!attempt && !cache.tag.empty() && !cache.parts.empty());
            current = cache;
        } else if (!first) {
            expect(response);
            current.parts = parseManifest(response.body);
            current.tag = response.tag;
            size_t start = 0;
            if (!cache.parts.empty() && current.parts.front() == cache.parts.front()) {
                // A generation is append-only. A shorter or divergent chain may
                // be a stale response. Never propagate its apparent deletions.
                require(current.parts.size() >= cache.parts.size() &&
                        equal(cache.parts.begin(), cache.parts.end(), current.parts.begin()));
                current.rows = cache.rows;
                start = cache.parts.size();
            }
            bool obsolete = false;
            for (size_t i = start; i < current.parts.size(); ++i) {
                auto block = http.request("GET", path(current.parts, i));
                if (block.code == 404) { obsolete = true; break; }
                expect(block);
                applyBlock(current.rows, block.body);
            }
            if (obsolete) continue; // A compaction may have retired this generation.
        }
        auto rows = merge(cache.rows, local, current.rows);
        if (rows == current.rows) return current;
        if (!first && (current.tag.empty() || current.tag.rfind("W/", 0) == 0)) throw Error(428);
        bool compact = current.parts.size() >= maxParts;
        Parts parts = compact ? Parts{} : current.parts;
        parts.push_back(newId());
        auto body = changes(compact ? Rows{} : current.rows, rows);
        if (parts.size() == 1) expect(http.request("MKCOL", folder(parts)));
        auto block = path(parts, parts.size() - 1);
        expect(http.request("PUT", block, body));
        Reply published;
        if (first) {
            // Some DAV servers ignore If-None-Match: * on PUT. Publish by MOVE
            // with Overwrite: F so two devices can safely initialize together.
            auto staging = "init-" + parts.front() + ".dtb";
            expect(http.request("PUT", staging, manifest(parts)));
            published = http.request("MOVE", staging, {}, head);
            if (published.code == 409 || published.code == 412) removeOwned(http, staging);
            published.tag.clear();
        } else published = http.request("PUT", head, manifest(parts), current.tag);
        if (published.code == 409 || published.code == 412) {
            removeOwned(http, parts.size() == 1 ? folder(parts) : block);
            continue;
        }
        expect(published);
        if (compact) removeOwned(http, folder(current.parts));
        return {published.tag, std::move(parts), std::move(rows)};
    }
    throw Error(409);
}
} // namespace syncboard
