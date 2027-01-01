#include "dav.h"
#include <winhttp.h>
#include <wincrypt.h>
#include <algorithm>
#include <memory>
#include <sstream>

using namespace std;
namespace syncboard {
namespace {
struct Endpoint {
    wstring host, path, url;
    INTERNET_PORT port{};
    explicit Endpoint(wstring input) {
        if (input.empty() || input.size() > 2048 || input.find_first_of(L"\r\n\t #?\\") != wstring::npos)
            throw invalid_argument("WebDAV URL");
        if (input.back() != L'/') input += L'/';
        URL_COMPONENTSW u{};
        u.dwStructSize = sizeof(u);
        u.dwHostNameLength = u.dwUrlPathLength = u.dwPasswordLength = u.dwUserNameLength = DWORD(-1);
        if (!WinHttpCrackUrl(input.c_str(), DWORD(input.size()), 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS ||
            !u.dwHostNameLength || u.dwUserNameLength || u.dwPasswordLength || !u.dwUrlPathLength)
            throw invalid_argument("WebDAV URL");
        port = u.nPort;
        host.assign(u.lpszHostName, u.dwHostNameLength);
        path.assign(u.lpszUrlPath, u.dwUrlPathLength);
        url = input;
    }
};

bool safeTag(const string &tag) {
    return tag.size() <= 512 && tag != "*" && (tag.find(',') == string::npos || tag.front() == '"') &&
           all_of(tag.begin(), tag.end(), [](unsigned char c) { return c > 32 && c < 127; });
}

string protect(const string &input, bool encrypt) {
    DATA_BLOB source{DWORD(input.size()), reinterpret_cast<BYTE *>(const_cast<char *>(input.data()))}, dest{};
    auto ok = encrypt ? CryptProtectData(&source, L"DesktopTodoBoard WebDAV", nullptr, nullptr, nullptr,
                                          CRYPTPROTECT_UI_FORBIDDEN, &dest)
                      : CryptUnprotectData(&source, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &dest);
    if (!ok) throw runtime_error("credential storage");
    string result(reinterpret_cast<const char *>(dest.pbData), dest.cbData);
    SecureZeroMemory(dest.pbData, dest.cbData);
    LocalFree(dest.pbData);
    return result;
}

wstring basic(const Account &account) {
    auto value = utf8(account.user + L":" + account.password);
    DWORD size{};
    const auto bytes = reinterpret_cast<const BYTE *>(value.data());
    auto flags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
    if (!CryptBinaryToStringW(bytes, DWORD(value.size()), flags, nullptr, &size)) throw Error(0);
    wstring encoded(size, 0);
    if (!CryptBinaryToStringW(bytes, DWORD(value.size()), flags, encoded.data(), &size)) throw Error(0);
    encoded.resize(size);
    return L"Authorization: Basic " + encoded + L"\r\n";
}

using Handle = unique_ptr<void, decltype(&WinHttpCloseHandle)>;
struct WinDav final : Transport {
    Endpoint endpoint;
    wstring auth;
    Handle session{nullptr, WinHttpCloseHandle}, connection{nullptr, WinHttpCloseHandle};
    Result &stats;
    const atomic_bool &closing;
    WinDav(const Account &account, Result &result, const atomic_bool &stop)
        : endpoint(account.url), auth(basic(account)), stats(result), closing(stop) {
        session.reset(WinHttpOpen(L"DesktopTodoBoard/1.2", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
        if (!session || !WinHttpSetTimeouts(session.get(), 6000, 8000, 18000, 18000)) throw Error(0);
        connection.reset(WinHttpConnect(session.get(), endpoint.host.c_str(), endpoint.port, 0));
        if (!connection) throw Error(0);
    }

    Reply request(const string &method, const string &path, const string &body, const string &condition) override {
        if (closing && method == "GET") throw Error(0);
        auto target = endpoint.path + wide(path);
        Handle req(WinHttpOpenRequest(connection.get(), wide(method).c_str(), target.c_str(), nullptr,
                                     WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE),
                   WinHttpCloseHandle);
        DWORD disable = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
        if (!req || !WinHttpSetOption(req.get(), WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable)))
            throw Error(0);
        wstring headers = auth + L"Cache-Control: no-cache\r\n";
        if (!condition.empty()) {
            if (!safeTag(condition)) throw Error(428);
            if (method == "MOVE") headers += L"Overwrite: F\r\nDestination: " + endpoint.url + wide(condition);
            else headers += (method == "GET" ? L"If-None-Match: " : L"If-Match: ") + wide(condition);
            headers += L"\r\n";
        }
        if (method == "PUT") headers += L"Content-Type: application/octet-stream\r\n";
        ++stats.requests;
        if (!WinHttpSendRequest(req.get(), headers.c_str(), DWORD(headers.size()),
                                body.empty() ? nullptr : const_cast<char *>(body.data()),
                                DWORD(body.size()), DWORD(body.size()), 0) ||
            !WinHttpReceiveResponse(req.get(), nullptr)) throw Error(0);
        stats.uploaded += body.size();
        DWORD code{}, length = sizeof(code);
        if (!WinHttpQueryHeaders(req.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr,
                                 &code, &length, nullptr)) throw Error(0);
        Reply reply{int(code)};
        wchar_t etag[514]{};
        length = sizeof(etag);
        if (WinHttpQueryHeaders(req.get(), WINHTTP_QUERY_ETAG, nullptr, etag, &length, nullptr)) {
            reply.tag = utf8(etag);
            if (!safeTag(reply.tag)) throw Error(428);
        }
        if (code == 200 && method == "GET") {
            char buffer[16384];
            for (;;) {
                if (closing) throw Error(0);
                DWORD read{};
                if (!WinHttpReadData(req.get(), buffer, sizeof(buffer), &read)) throw Error(0);
                if (!read) break;
                if (reply.body.size() + read > (path == "head.dtb" ? 2048 : maxBlock)) throw Error(413);
                reply.body.append(buffer, read);
                stats.downloaded += read;
            }
        }
        return reply;
    }
};
} // namespace

bool validAccount(const Account &account) {
    try {
        Endpoint endpoint(account.url);
        return !account.user.empty() && !account.password.empty() &&
               account.user.find_first_of(L":\r\n") == wstring::npos &&
               account.password.find_first_of(L"\r\n") == wstring::npos && validId(account.key);
    } catch (const exception &) {
        return false;
    }
}

Account loadAccount(const fs::path &dir) {
    auto path = dir / L"webdav.dpapi";
    if (!fs::exists(path)) return {};
    istringstream input(protect(readFile(path), false));
    Account account;
    string automatic, url, user, password;
    if (!getline(input, account.key) || !getline(input, automatic) || !getline(input, url) ||
        !getline(input, user) || !getline(input, password)) throw runtime_error("account");
    account.automatic = automatic == "1";
    account.url = wide(url);
    account.user = wide(user);
    account.password = wide(password);
    if (!validAccount(account)) throw runtime_error("account");
    return account;
}

void saveAccount(const fs::path &dir, const Account &account) {
    auto path = dir / L"webdav.dpapi";
    if (!account.configured()) {
        fs::remove(path);
        return;
    }
    if (!validAccount(account)) throw invalid_argument("account");
    auto plain = account.key + (account.automatic ? "\n1\n" : "\n0\n") +
                 utf8(account.url + L"\n" + account.user + L"\n" + account.password);
    atomicWrite(path, protect(plain, true));
}

State loadState(const fs::path &dir, const Account &account) {
    auto path = dir / L"webdav.state";
    if (!account.configured() || !fs::exists(path)) return {};
    istringstream input(readFile(path));
    string key, head, block;
    State state;
    if (!getline(input, key) || key != account.key) return {};
    if (!getline(input, state.tag) || !safeTag(state.tag) || !getline(input, head) || !getline(input, block))
        throw runtime_error("cache");
    state.parts = parseManifest(head + "\n");
    applyBlock(state.rows, block);
    return state;
}

void saveState(const fs::path &dir, const Account &account, const State &state) {
    atomicWrite(dir / L"webdav.state", account.key + "\n" + state.tag + "\n" + manifest(state.parts) +
                                        changes({}, state.rows));
}

static Result synchronize(const Account &account, const State &cache, const Workspaces &local, const atomic_bool &closing) {
    Result result;
    WinDav http(account, result, closing);
    result.sent = fromBoard(local, cache.rows);
    result.state = syncboard::exchange(http, cache, result.sent);
    return result;
}

void Service::configure(const Account &next) {
    if (busy()) throw runtime_error("sync busy");
    bool reset = account.key != next.key;
    saveAccount(dir, next);
    account = next;
    if (reset) {
        cache = {};
        cacheDirty = false;
        error_code ignored;
        fs::remove(dir / L"webdav.state", ignored);
    }
    failures = 0;
    status.clear();
}

void Service::open(const fs::path &directory) {
    dir = directory;
    account = loadAccount(dir);
    cache = loadState(dir, account);
}

void Service::start(const Workspaces &spaces, bool notify) {
    if (!account.configured() || busy()) return;
    manual = notify;
    dirty = false;
    pending = async(launch::async, synchronize, account, cache, spaces, cref(closing));
}

bool Service::ready() const {
    return busy() && pending.wait_for(chrono::milliseconds(0)) == future_status::ready;
}

bool Service::finish(Store &store, Workspaces &spaces, Result &stats) {
    stats = pending.get();
    auto &state = stats.state;
    auto now = fromBoard(spaces, stats.sent);
    auto merged = rebase(stats.sent, now, state.rows, cache.parts.empty());
    bool changed = !(now == merged);
    auto next = changed ? toBoard(merged, spaces.current()) : spaces;
    if (readFile(store.path) != store.snapshot) throw runtime_error("external edit");
    if (changed) store.save(next);
    spaces = std::move(next);
    if (cacheDirty || state.parts != cache.parts || state.tag != cache.tag) {
        try {
            saveState(dir, account, state);
            cacheDirty = false;
        } catch (const exception &) {
            // The board was already committed. Rebuild the UI and retry the cache next time.
            cacheDirty = true;
            stats.cacheSaved = false;
        }
    }
    cache = std::move(state);
    failures = 0;
    return changed;
}
} // namespace syncboard
