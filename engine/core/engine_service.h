#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

#include "apply.h"
#include "config.h"
#include "profiles.h"

namespace wincust {

inline constexpr size_t kMaxMessageBytes = 64 * 1024;

// Handles the messages of the UI. Not thread safe: call everything from one thread.
// The protocol is described in shared/protocol.md.
class EngineService {
public:
    struct Hooks {
        std::function<void()> settingsChanged = [] {};
        std::function<void(const Config&)> configChanged = [](const Config&) {};
        std::function<void(const std::string&)> profileChanged = [](const std::string&) {};
        std::function<void(bool)> editWidgets = [](bool) {};
        std::function<bool()> autostartGet = [] { return false; };
        std::function<bool(bool)> autostartSet = [](bool) { return false; };
        std::function<nlohmann::json()> pcInfo = [] { return nlohmann::json::object(); };
        std::function<nlohmann::json()> advice = [] { return nlohmann::json::array(); };
        std::function<nlohmann::json()> installedApps = [] { return nlohmann::json::array(); };
        std::function<nlohmann::json()> accounts = [] { return nlohmann::json::array(); };
        // False when the app is not known or has no usable uninstaller.
        std::function<bool(const std::string&)> uninstallApp = [](const std::string&) { return false; };
        std::function<nlohmann::json()> wallpaperApps = [] { return nlohmann::json::array(); };
        // False when the app is not installed. The id comes from the UI and is checked by the hook.
        std::function<bool(const std::string&)> openWallpaperApp = [](const std::string&) { return false; };
        // Only a fixed list of links; false for anything else.
        std::function<bool(const std::string&)> openLink = [](const std::string&) { return false; };
        // Checks a picture and copies it into WinCust's folder; nullopt when it is not a picture.
        std::function<std::optional<std::wstring>(const std::wstring&)> prepareWallpaper =
            [](const std::wstring&) -> std::optional<std::wstring> { return std::nullopt; };
        std::function<nlohmann::json()> desktopPreview = [] { return nlohmann::json{{"ok", false}}; };
        // Starts WinCust elevated to make a Windows restore point; false when it could not be started.
        // window: the open WinCust window, which owns the UAC prompt (0 when unknown).
        std::function<bool(uint64_t window)> startRestorePoint = [](uint64_t) { return false; };
        // idle, waiting, done, off, failed or cancelled.
        std::function<std::string()> restorePointState = [] { return std::string("idle"); };
        std::function<bool()> restartToFirmware = [] { return false; };
        std::function<uint64_t()> nowMs;
        uint64_t countdownMs = 15000;
    };

    EngineService(RegistryRoot root, std::filesystem::path dir, Hooks hooks);

    // Rolls back what an earlier run left unconfirmed. Call once, before anything else.
    void start();
    // One JSON line in, one JSON line out (without the newline).
    std::string handleMessage(std::string_view line);
    // Call regularly while needsTick() is true.
    void tick();
    bool needsTick() const { return deadline_ != 0; }
    // The process is about to end: an unconfirmed Apply is rolled back now.
    void shutdown();

    ApplyService::RestoreReport restoreAll(bool overwriteOutside);
    const Config& config() const { return config_; }
    const std::string& activeProfile() const { return profile_.active; }
    bool setConfig(const Config& config);

private:
    using Reply = nlohmann::json;

    Reply getState() const;
    Reply keep();
    Reply setWallpaper(const nlohmann::json& message);
    Reply listProfiles() const;
    Reply applyProfile(const nlohmann::json& message);
    bool rollBack();
    void restoreWidgets();
    bool setProfile(ProfileState state);
    Reply apply(const nlohmann::json& message);
    Reply changeConfig(const nlohmann::json& message);
    Reply confirmed(const std::string& name, const nlohmann::json& message);
    int secondsLeft() const;

    RegistryRoot root_;
    Hooks hooks_;
    std::filesystem::path configPath_;
    ApplyService apply_;
    Config config_;
    std::filesystem::path profilePath_;
    std::filesystem::path widgetsBeforePath_;  // exists while an Apply that also changed widgets waits for Keep
    ProfileState profile_;
    std::optional<ProfileState> nextProfile_;  // becomes active when the user keeps the change
    uint64_t deadline_ = 0;  // 0 = no countdown
    bool rollbackProblem_ = false;
};

}  // namespace wincust
