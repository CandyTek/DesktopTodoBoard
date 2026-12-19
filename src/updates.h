#pragma once
#include "labels.h"
#include <cautoupdatergithub.h>
#include <filesystem>
#include <future>
#include <optional>

namespace updates {
enum class Frequency { weekly, daily, manual };
using Release = CAutoUpdaterGithub::VersionEntry;

struct Settings {
    Frequency frequency = Frequency::weekly;
    std::int64_t lastCheck = 0;
    std::wstring ignored;
    void load(const std::filesystem::path &ini);
    bool save(const std::filesystem::path &ini) const;
    bool due(std::int64_t now) const;
    bool notify(const std::wstring &version, bool manual) const;
};

bool newer(const std::string &current, const std::string &candidate);
bool matchesPackage(const std::string &version, const std::string &url);
std::optional<Release> latest(const CAutoUpdaterGithub::ChangeLog &log);

struct Result {
    std::optional<Release> release;
    std::string error;
};

class Service {
    std::filesystem::path ini;
    Settings settings;
    std::future<Result> pending;
    bool dismissed = false;
    void save(HWND owner, Language language) const;
public:
    void load(const std::filesystem::path &file);
    Frequency frequency() const { return settings.frequency; }
    void setFrequency(HWND owner, Language language, Frequency value);
    UINT nextInterval() const;
    // True only after explicit approval, successful verification and staging.
    bool check(HWND owner, Language language, const std::filesystem::path &customData, bool manual);
};
} // namespace updates
