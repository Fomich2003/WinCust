#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

#include "apply.h"
#include "config.h"

namespace wincust {

inline constexpr size_t kMaxMessageBytes = 64 * 1024;

// Handles the messages of the UI. Not thread safe: call everything from one thread.
// The protocol is described in shared/protocol.md.
class EngineService {
public:
    struct Hooks {
        std::function<void()> settingsChanged = [] {};
        std::function<void(const Config&)> configChanged = [](const Config&) {};
        std::function<bool()> autostartGet = [] { return false; };
        std::function<bool(bool)> autostartSet = [](bool) { return false; };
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
    bool setConfig(const Config& config);

private:
    using Reply = nlohmann::json;

    Reply getState() const;
    Reply apply(const nlohmann::json& message);
    Reply changeConfig(const nlohmann::json& message);
    int secondsLeft() const;

    RegistryRoot root_;
    Hooks hooks_;
    std::filesystem::path configPath_;
    ApplyService apply_;
    Config config_;
    uint64_t deadline_ = 0;  // 0 = no countdown
    bool rollbackProblem_ = false;
};

}  // namespace wincust
