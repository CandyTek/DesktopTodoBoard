#include "updates.h"
#include "board_version.h"
#include <commctrl.h>
#include <array>
#include <atomic>
#include <charconv>
#include <ctime>
#include <thread>

// TaskDialogIndirect needs version 6 in every executable that links this object.
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' " \
                        "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace updates {
namespace {
constexpr char repository[] = "CandyTek/DesktopTodoBoard";
using Version = std::array<unsigned, 3>;

std::optional<Version> parseVersion(const std::string &text) {
    Version version{};
    auto pos = text.data(), end = pos + text.size();
    for (size_t i = 0; i < version.size(); ++i) {
        if (i && (pos == end || *pos++ != '.')) return {};
        auto part = std::from_chars(pos, end, version[i]);
        if (part.ec != std::errc{} || version[i] > 65535) return {};
        pos = part.ptr;
    }
    if (pos != end) return {};
    return version;
}

std::wstring wide(const std::string &s) {
    std::wstring value(s.size(), 0);
    value.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), value.data(), int(value.size())));
    return value;
}

struct Listener final : CAutoUpdaterGithub::UpdateStatusListener {
    Result result;
    std::atomic<int> *progress = nullptr;
    void onUpdateAvailable(const CAutoUpdaterGithub::ChangeLog &log) override { result.release = latest(log); }
    void onUpdateDownloadProgress(float percent) override {
        if (progress) *progress = int(percent);
    }
    void onUpdateDownloadFinished() override {}
    void onUpdateError(const std::string &message) override { result.error = message; }
};

Result query() {
    Listener listener;
    CAutoUpdaterGithub updater(repository, BOARD_VERSION, newer);
    updater.setAssetFilter(matchesPackage);
    updater.setUpdateStatusListener(&listener);
    updater.checkForUpdates();
    return std::move(listener.result);
}

Result install(const Release &release, const std::wstring &arguments, std::atomic<int> &progress) {
    Listener listener;
    listener.progress = &progress;
    CAutoUpdaterGithub updater(repository, BOARD_VERSION);
    updater.setUpdateStatusListener(&listener);
    updater.downloadAndInstallUpdate(release, {L"DesktopTodoBoard.exe", arguments});
    return std::move(listener.result);
}

bool ready(const std::future<Result> &task) {
    return task.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

struct Progress {
    const std::future<Result> &task;
    Language language;
    std::atomic<int> *percent;
    bool completed = false;
    bool preparing = false;

    static HRESULT CALLBACK callback(HWND dialog, UINT msg, WPARAM, LPARAM, LONG_PTR data) {
        auto &self = *reinterpret_cast<Progress *>(data);
        if (msg == TDN_CREATED) {
            if (self.percent) SendMessageW(dialog, TDM_ENABLE_BUTTON, IDOK, FALSE);
            else SendMessageW(dialog, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 0);
        } else if (msg == TDN_TIMER) {
            if (ready(self.task)) {
                self.completed = true;
                if (self.percent) SendMessageW(dialog, TDM_ENABLE_BUTTON, IDOK, TRUE);
                SendMessageW(dialog, TDM_CLICK_BUTTON, self.percent ? IDOK : IDCANCEL, 0);
            } else if (self.percent) {
                int value = self.percent->load();
                SendMessageW(dialog, TDM_SET_PROGRESS_BAR_POS, value, 0);
                if (value == 100 && !self.preparing) {
                    self.preparing = true;
                    SendMessageW(dialog, TDM_SET_ELEMENT_TEXT, TDE_MAIN_INSTRUCTION,
                                 reinterpret_cast<LPARAM>(label::preparing.get(self.language)));
                }
            }
        }
        return S_OK;
    }

    bool show(HWND owner) {
        if (ready(task)) return true;
        TASKDIALOGCONFIG config{sizeof(config)};
        config.hwndParent = owner;
        config.pszWindowTitle = label::updates.get(language);
        config.pszMainInstruction = (percent ? label::downloading : label::checking).get(language);
        config.dwFlags = TDF_CALLBACK_TIMER | (percent ? TDF_SHOW_PROGRESS_BAR : TDF_SHOW_MARQUEE_PROGRESS_BAR);
        TASKDIALOG_BUTTON button{percent ? IDOK : IDCANCEL, (percent ? label::ok : label::cancel).get(language)};
        config.cButtons = 1;
        config.pButtons = &button;
        config.pfCallback = callback;
        config.lpCallbackData = reinterpret_cast<LONG_PTR>(this);
        if (FAILED(TaskDialogIndirect(&config, nullptr, nullptr, nullptr))) return true;
        return completed;
    }
};

enum Choice { start = 100, ignore, stop };
int prompt(HWND owner, Language language, const Release &release) {
    auto title = std::wstring(label::newVersion.get(language)) + wide(release.versionString);
    auto current = std::wstring(label::currentVersion.get(language)) + BOARD_VERSION_W;
    auto notes = wide(release.releaseNotes);
    if (notes.size() > 800) notes = notes.substr(0, 800) + L"…";
    TASKDIALOG_BUTTON buttons[] = {{start, label::startUpdate.get(language)},
                                   {ignore, label::ignoreVersion.get(language)},
                                   {stop, label::stopUpdates.get(language)},
                                   {IDCANCEL, label::later.get(language)}};
    TASKDIALOGCONFIG config{sizeof(config)};
    config.hwndParent = owner;
    config.pszWindowTitle = label::updates.get(language);
    config.pszMainInstruction = title.c_str();
    config.pszContent = current.c_str();
    if (!notes.empty()) {
        config.pszExpandedInformation = notes.c_str();
        config.pszExpandedControlText = config.pszCollapsedControlText = label::notes.get(language);
    }
    config.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION;
    config.cButtons = UINT(std::size(buttons));
    config.pButtons = buttons;
    config.nDefaultButton = IDCANCEL;
    int choice = IDCANCEL;
    TaskDialogIndirect(&config, &choice, nullptr, nullptr);
    return choice;
}
} // namespace

void Settings::load(const std::filesystem::path &ini) {
    UINT mode = GetPrivateProfileIntW(L"Updates", L"Frequency", 0, ini.c_str());
    frequency = mode <= UINT(Frequency::manual) ? Frequency(mode) : Frequency::weekly;
    wchar_t text[64]{};
    GetPrivateProfileStringW(L"Updates", L"LastCheck", L"", text, DWORD(std::size(text)), ini.c_str());
    lastCheck = _wcstoi64(text, nullptr, 10);
    GetPrivateProfileStringW(L"Updates", L"IgnoredVersion", L"", text, DWORD(std::size(text)), ini.c_str());
    ignored = text;
}

bool Settings::save(const std::filesystem::path &ini) const {
    auto put = [&](LPCWSTR key, const std::wstring &value) {
        return WritePrivateProfileStringW(L"Updates", key, value.c_str(), ini.c_str());
    };
    return put(L"Frequency", std::to_wstring(int(frequency))) &&
           put(L"LastCheck", std::to_wstring(lastCheck)) && put(L"IgnoredVersion", ignored);
}

bool Settings::due(std::int64_t now) const {
    if (frequency == Frequency::manual) return false;
    return lastCheck <= 0 || lastCheck > now ||
           now - lastCheck >= (frequency == Frequency::daily ? 1 : 7) * 86400;
}

bool Settings::notify(const std::wstring &version, bool manual) const {
    return manual || (frequency != Frequency::manual && version != ignored);
}

bool newer(const std::string &current, const std::string &candidate) {
    auto a = parseVersion(current), b = parseVersion(candidate);
    return a && b && *a < *b;
}

bool matchesPackage(const std::string &version, const std::string &url) {
    return parseVersion(version) && url == "https://github.com/" + std::string(repository) + "/releases/download/v" +
        version + "/DesktopTodoBoard-v" + version + "-windows-x64.zip";
}

std::optional<Release> latest(const CAutoUpdaterGithub::ChangeLog &log) {
    std::optional<Release> best;
    for (const auto &entry : log) {
        if (entry.isPrerelease || !parseVersion(entry.versionString)) continue;
        if (!best || newer(best->versionString, entry.versionString)) best = entry;
    }
    return best;
}

void Service::load(const std::filesystem::path &file) {
    ini = file;
    settings.load(ini);
}

void Service::save(HWND owner, Language language) const {
    if (!settings.save(ini))
        MessageBoxW(owner, label::updateSaveError.get(language), label::updates.get(language), MB_ICONWARNING);
}

void Service::setFrequency(HWND owner, Language language, Frequency value) {
    settings.frequency = value;
    if (value == Frequency::manual) dismissed = true;
    save(owner, language);
}

UINT Service::nextInterval() const {
    if (pending.valid()) return 300;
    return settings.frequency == Frequency::manual ? 0 : 60000;
}

bool Service::check(HWND owner, Language language, const std::filesystem::path &customData, bool manual) {
    auto report = [&](const label::Text &title, const std::wstring &detail, PCWSTR icon = TD_ERROR_ICON) {
        TASKDIALOG_BUTTON button{IDOK, label::ok.get(language)};
        TASKDIALOGCONFIG config{sizeof(config)};
        config.hwndParent = owner;
        config.pszWindowTitle = label::updates.get(language);
        config.pszMainInstruction = title.get(language);
        config.pszContent = detail.c_str();
        config.pszMainIcon = icon;
        config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
        config.cButtons = 1;
        config.pButtons = &button;
        TaskDialogIndirect(&config, nullptr, nullptr, nullptr);
    };
    bool installing = false;
    try {
        if (!pending.valid()) {
            const auto now = std::time(nullptr);
            if (!manual && !settings.due(now)) return false;
            // Only the future crosses threads. Closing a board never waits for an automatic network check.
            std::packaged_task<Result()> task(query);
            auto result = task.get_future();
            std::thread(std::move(task)).detach();
            pending = std::move(result);
            dismissed = false;
            settings.lastCheck = now;
            settings.save(ini);
        }
        if (manual) {
            if (!Progress{pending, language, nullptr}.show(owner)) {
                dismissed = true;
                return false;
            }
        } else if (!ready(pending)) return false;
        auto result = pending.get();
        if (!manual && (dismissed || settings.frequency == Frequency::manual)) return false;
        if (!result.error.empty()) {
            if (manual) report(label::updateError, wide(result.error));
            return false;
        }
        if (!result.release) {
            if (manual) report(label::upToDate, std::wstring(label::currentVersion.get(language)) + BOARD_VERSION_W,
                               TD_INFORMATION_ICON);
            return false;
        }
        const Release &release = *result.release;
        auto version = wide(release.versionString);
        if (!settings.notify(version, manual)) return false;
        if (!matchesPackage(release.versionString, release.versionUpdateUrl) ||
            !release.versionUpdateSize || release.versionUpdateSha256.empty()) {
            if (manual) report(label::updateError, label::noPackage.get(language));
            return false;
        }
        switch (prompt(owner, language, release)) {
        case ignore:
            settings.ignored = version;
            save(owner, language);
            return false;
        case stop:
            setFrequency(owner, language, Frequency::manual);
            return false;
        case start: break;
        default: return false;
        }
        installing = true;
        std::wstring arguments = IsWindowVisible(owner) ? L"" : L"--hidden";
        if (!customData.empty()) {
            if (!arguments.empty()) arguments += L" ";
            arguments += L"--data \"" + customData.wstring() + L"\"";
        }
        std::atomic<int> progress{0};
        auto download = std::async(std::launch::async, install, release, arguments, std::ref(progress));
        Progress{download, language, &progress}.show(owner);
        auto outcome = download.get();
        if (outcome.error.empty()) return true;
        report(label::installError, wide(outcome.error));
    } catch (const std::exception &e) {
        if (manual || installing) report(installing ? label::installError : label::updateError, wide(e.what()));
    }
    return false;
}
} // namespace updates
