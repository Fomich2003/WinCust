#pragma once
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

namespace wincust {

// App preferences. Defaults are what a first launch gets: everything off.
struct Config {
    struct Clock {
        bool enabled = false;
        int x = 100;
        int y = 100;
        int size = 60;  // 28..96
        bool showDate = true;
        bool showSeconds = false;
        bool operator==(const Clock&) const = default;
    };
    struct System {
        bool enabled = false;
        int x = 100;
        int y = 260;
        bool operator==(const System&) const = default;
    };

    std::string language;  // "", "uk" or "en"; empty means follow Windows
    bool wizardDone = false;
    Clock clock;
    System system;

    bool operator==(const Config&) const = default;

    // Unknown keys are ignored, wrong types keep the default, numbers are clamped.
    static Config fromJson(const nlohmann::json& root);
    nlohmann::json toJson() const;

    // A missing file gives defaults. A broken file is kept as "<name>.bad" and gives defaults.
    static Config load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path) const;
};

}  // namespace wincust
