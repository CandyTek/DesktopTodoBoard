#pragma once
#include "sync.h"
#include <windows.h>
#include <atomic>
#include <future>

namespace syncboard {
struct Account {
    std::wstring url = L"https://dav.jianguoyun.com/dav/DesktopTodoBoard/";
    std::wstring user, password;
    bool automatic = true;
    std::string key; // Ties a local baseline to one URL and account.
    bool configured() const { return !key.empty(); }
};
bool validAccount(const Account &account);
Account loadAccount(const fs::path &dir);
void saveAccount(const fs::path &dir, const Account &account);
State loadState(const fs::path &dir, const Account &account);
void saveState(const fs::path &dir, const Account &account, const State &state);

struct Result {
    State state;
    Rows sent;
    size_t uploaded{}, downloaded{};
    int requests{};
    bool cacheSaved = true;
};
struct Service {
    fs::path dir;
    Account account;
    State cache;
    std::atomic_bool closing{false};
    std::future<Result> pending;
    std::wstring status;
    bool manual = false, dirty = false, cacheDirty = false;
    int failures = 0;
    bool busy() const { return pending.valid(); }
    bool automatic() const { return account.configured() && account.automatic; }
    void configure(const Account &next);
    void open(const fs::path &directory);
    void start(const Workspaces &spaces, bool notify);
    bool ready() const;
    bool finish(Store &store, Workspaces &spaces, Result &stats);
};
} // namespace syncboard
