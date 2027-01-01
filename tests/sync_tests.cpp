#include "dav.h"
#include <algorithm>
#include <iostream>
#include <functional>

using namespace syncboard;
using namespace std;
#define CHECK(expr) do { if (!(expr)) throw runtime_error("failed " #expr " at line " + to_string(__LINE__)); } while (0)

namespace {
struct MemoryDav : Transport {
    map<string, string> files;
    vector<string> log;
    int revision = 0;
    bool missingRoot = false;
    size_t up{}, down{};
    function<void()> racingWriter;
    string tag() { return "opaque-" + to_string(revision); }
    Reply request(const string &method, const string &path, const string &data, const string &condition) override {
        log.push_back(method + " " + path);
        up += data.size();
        if (method == "GET") {
            if (missingRoot) return {409};
            if (!files.count(path)) return {404};
            if (condition == tag()) return {304};
            down += files.at(path).size();
            return {200, files.at(path), tag()};
        }
        if (method == "MKCOL") {
            if (path.empty()) missingRoot = false;
            return {201};
        }
        if ((method == "MOVE" || (method == "PUT" && path == "head.dtb")) && racingWriter)
            std::exchange(racingWriter, {})();
        if (method == "MOVE") {
            CHECK(condition == "head.dtb");
            if (files.count(condition)) return {409};
            files[condition] = files.at(path);
            files.erase(path);
            ++revision;
            return {201};
        }
        if (method == "PUT") {
            if (path == "head.dtb") {
                CHECK(!condition.empty());
                if (condition != tag()) return {412};
                ++revision;
            }
            files[path] = data;
            return {204}; // Nutstore does not return a validator on PUT.
        }
        CHECK(method == "DELETE" && !path.empty());
        for (auto it = files.begin(); it != files.end();) {
            if (it->first.rfind(path, 0) == 0) it = files.erase(it);
            else ++it;
        }
        return {204};
    }
};

template<class F> void rejects(F f) {
    try { f(); } catch (const exception &) { return; }
    throw runtime_error("invalid input accepted");
}

void testSync() {
    MemoryDav remote;
    Workspaces data;
    auto &list = data.current().tasks;
    for (int i = 0; i < 150; ++i) list.push_back({L"任务 " + to_wstring(i) + L"\r\n📝 第二行"});
    data.current().erase(8);
    list.push_back({list.front().text, false, true, true});
    const auto original = fromBoard(data, {});
    auto alice = syncboard::exchange(remote, {}, original);
    auto full = remote.up;
    CHECK(remote.files.size() == 2);
    CHECK(alice.rows == original);
    MemoryDav nutstore;
    nutstore.missingRoot = true;
    auto initialized = syncboard::exchange(nutstore, {}, original);
    CHECK(initialized.rows == original && !nutstore.missingRoot && nutstore.log.at(2) == "GET head.dtb");
    nutstore.missingRoot = true;
    rejects([&] { syncboard::exchange(nutstore, initialized, original); });
    CHECK(nutstore.missingRoot);
    Workspaces fresh;
    auto sent = fromBoard(fresh, {});
    fresh.current().tasks.push_back({L"新建于同步期间"});
    auto pending = rebase(sent, fromBoard(fresh, sent), original, true);
    CHECK(pending.size() == original.size() + 1);
    CHECK(pending.at(fresh.current().tasks.front().id).parent == data.current().id);
    auto bob = syncboard::exchange(remote, {}, fromBoard(Workspaces{}, {}));
    CHECK(bob.rows == original);
    CHECK(toBoard(bob.rows, {}).current().tasks.back().pinned);
    remote.up = remote.down = 0;
    remote.log.clear();
    bob = syncboard::exchange(remote, bob, bob.rows);
    CHECK(remote.log.size() == 1 && !remote.down && !remote.up);
    auto changed = bob.rows;
    const auto task = list.front().id;
    changed[task].flags = 1;
    auto toggle = changes(original, changed);
    CHECK(toggle.size() < 64 && toggle.find("任务") == string::npos);
    Rows applied = original;
    applyBlock(applied, toggle);
    CHECK(applied == changed);
    auto longNote = original;
    longNote.at(task).text = string(8192, 'x');
    auto checkedNote = longNote;
    checkedNote.at(task).flags = 1;
    CHECK(changes(longNote, checkedNote) == toggle);
    const string padding(4096, 'x');
    longNote.at(task).text = "表" + padding + "🚀\n上海" + padding;
    checkedNote.at(task).text = "表" + padding + "🚁\n北京" + padding;
    checkedNote.at(task).rank += 123;
    auto fragment = changes(longNote, checkedNote);
    CHECK(fragment.size() < 128 && fragment.find("splice") != string::npos);
    cout << "long UTF-8 note: " << checkedNote.at(task).text.size() << " bytes, patch " << fragment.size() << "\n";
    auto rebuilt = longNote;
    applyBlock(rebuilt, fragment);
    CHECK(rebuilt == checkedNote);
    for (auto &text : {string("前") + padding, padding + "后", padding, padding + "🚁" + padding,
                       string("表") + padding + "🚀\n上涂" + padding}) {
        checkedNote.at(task).text = text;
        rebuilt = longNote;
        applyBlock(rebuilt, changes(longNote, checkedNote));
        CHECK(rebuilt == checkedNote);
    }
    for (string position : {"1,0", "0,1", "0,90000", "-1,0", "90000,0"}) rejects([&] {
        auto r = longNote;
        applyBlock(r, "{\"v\":1,\"splice\":[[\"" + task + "\",0," + position + ",\"X\"]]}");
    });
    bob = syncboard::exchange(remote, bob, changed);
    CHECK(remote.up < 512 && remote.up < full / 10 && !remote.down);
    cout << "payload bytes: initial " << full << ", one toggle " << remote.up << ", unchanged 0\n";
    auto stale = remote;
    stale.files["head.dtb"] = manifest(alice.parts);
    rejects([&] { syncboard::exchange(stale, bob, bob.rows); });
    stale.files["head.dtb"] = manifest({bob.parts.front(), newId()});
    rejects([&] { syncboard::exchange(stale, bob, bob.rows); });
    CHECK(stale.up == remote.up);
    remote.up = remote.down = 0;
    auto copy = original;
    copy[task].text = "修改";
    alice = syncboard::exchange(remote, alice, copy);
    CHECK(alice.rows.at(task).flags == 1 && alice.rows.at(task).text == "修改");
    CHECK(remote.down < 512);
    bob = syncboard::exchange(remote, bob, bob.rows);
    CHECK(alice.rows == bob.rows);
    auto edit = bob.rows;
    edit[task].text = "phone";
    auto edit2 = alice.rows;
    edit2[task].text = "desktop";
    remote.racingWriter = [&] { alice = syncboard::exchange(remote, alice, edit2); };
    bob = syncboard::exchange(remote, bob, edit);
    CHECK(bob.rows.size() == original.size() + 1);
    CHECK(bob.rows.at(task).text == "desktop");
    CHECK(any_of(bob.rows.begin(), bob.rows.end(), [](auto &entry) { return entry.second.text == "phone"; }));
    auto reordered = data;
    reordered.current().move(145, 2);
    auto moved = fromBoard(reordered, original);
    CHECK(changes(original, moved).size() < 250);
    CHECK(toBoard(moved, {}).current().tasks[2].id == list[145].id);
    auto b = toBoard(bob.rows, {});
    auto &items = b.current().tasks;
    auto originalTask = find_if(items.begin(), items.end(), [&](auto &t) { return t.id == task; });
    CHECK(originalTask != items.end());
    b.current().erase(int(originalTask - items.begin()));
    auto deleted = fromBoard(b, bob.rows);
    bob = syncboard::exchange(remote, bob, deleted);
    alice = syncboard::exchange(remote, alice, alice.rows);
    CHECK(alice.rows.at(task).flags & 8);
    CHECK(bob.rows == alice.rows);
    auto restored = toBoard(bob.rows, {});
    restored.current().restore();
    CHECK(restored.setName(L"其他", true));
    restored.active = 0;
    restored.transfer(int(restored.current().tasks.size()) - 1, 1);
    bob = syncboard::exchange(remote, bob, fromBoard(restored, bob.rows));
    CHECK(bob.rows.at(task).parent == restored.boards[1].id && !(bob.rows.at(task).flags & 8));
    for (size_t i = 0; i < maxParts + 1; ++i) {
        auto next = bob.rows;
        next.at(task).flags ^= 4;
        bob = syncboard::exchange(remote, bob, next);
    }
    alice = syncboard::exchange(remote, alice, alice.rows);
    CHECK(alice.rows == bob.rows && remote.files.size() == bob.parts.size() + 1);
    remote.files.erase("head.dtb");
    rejects([&] { syncboard::exchange(remote, bob, bob.rows); });
    CHECK(!remote.files.count("head.dtb"));
    rejects([] { parseManifest("DTB1 ../x\n"); });
    rejects([] { parseManifest("DTB2"); });
    rejects([] { Rows r; applyBlock(r, R"({"v":1,"put":[],"remove":[]})"); });
    rejects([] { Rows r; applyBlock(r, R"({"v":1,"put":[["id","-",1,16,"X"]],"remove":[]})"); });
    // Simultaneous first publication cannot replace the winning first board.
    MemoryDav blank;
    Workspaces other;
    other.current().tasks.push_back({L"other"});
    blank.racingWriter = [&] { syncboard::exchange(blank, {}, original); };
    auto linked = syncboard::exchange(blank, {}, fromBoard(other, {}));
    CHECK(linked.rows.size() == original.size() + 1);
    CHECK(blank.files.size() == 3);
    CHECK(toBoard(linked.rows, {}).size() == 1);
}

void testFiles() {
    auto dir = fs::temp_directory_path() / newId();
    fs::create_directory(dir);
    Account account;
    account.user = L"测试";
    account.password = L"not-a-real-password";
    account.key = newId();
    saveAccount(dir, account);
    CHECK(readFile(dir / L"webdav.dpapi").find(utf8(account.password)) == string::npos);
    CHECK(loadAccount(dir).password == account.password);
    auto injected = account;
    injected.url = L"http://example.net/";
    CHECK(!validAccount(injected));
    injected.url = L"https://alice@example.net/";
    CHECK(!validAccount(injected));
    injected.url = L"https://example.net/\r\nOther: false";
    CHECK(!validAccount(injected));
    State state{"opaque", {newId()}, fromBoard(Workspaces{}, {})};
    saveState(dir, account, state);
    CHECK(loadState(dir, account).rows == state.rows);
    Store missing{dir / "board.json", {}};
    rejects([&] { missing.open({}); });
    CHECK(!fs::exists(missing.path));
    account.key = newId();
    CHECK(loadState(dir, account).rows.empty());
    saveAccount(dir, {});
    CHECK(!loadAccount(dir).configured());
    fs::remove_all(dir);
}

// Explicit, opt-in interoperability harness. CTest never uses accounts or the network.
void live(const fs::path &dir) {
    Service service;
    service.open(dir);
    CHECK(service.account.configured());
    Store store{dir / L"board.json", {}};
    auto board = store.open({});
    service.start(board, false);
    Result stats;
    service.finish(store, board, stats);
    cout << "requests " << stats.requests << " up " << stats.uploaded << " down " << stats.downloaded
         << " rows " << service.cache.rows.size() << " parts " << service.cache.parts.size() << endl;
}
} // namespace

int wmain(int argc, wchar_t **argv) {
    try {
        if (argc == 3 && wstring(argv[1]) == L"--sync") live(argv[2]);
        else {
            testSync();
            testFiles();
        }
    } catch (const Error &e) {
        cerr << "WebDAV " << e.code << endl;
        return 1;
    } catch (const exception &e) {
        cerr << (argc == 1 ? e.what() : "Invalid configuration, data or storage") << endl;
        return 1;
    }
    return 0;
}
