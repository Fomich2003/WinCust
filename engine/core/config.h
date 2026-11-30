#pragma once
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

namespace wincust {

enum class WidgetId { Clock, System, Network, Disk, Battery, Music };
inline constexpr size_t kWidgetCount = 6;

struct WidgetPlace {
    bool enabled = false;
    int x = 100;
    int y = 100;
    bool operator==(const WidgetPlace&) const = default;
};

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

    std::string language;  // "", "uk" or "en"; empty means follow Windows
    bool wizardDone = false;
    Clock clock;
    WidgetPlace system{false, 100, 260};
    WidgetPlace network{false, 100, 340};
    WidgetPlace disk{false, 100, 420};
    WidgetPlace battery{false, 100, 500};
    WidgetPlace music{false, 100, 560};

    bool operator==(const Config&) const = default;

    WidgetPlace place(WidgetId id) const;
    void move(WidgetId id, int x, int y);

    // Unknown keys are ignored, wrong types keep the default, numbers are clamped.
    static Config fromJson(const nlohmann::json& root);
    nlohmann::json toJson() const;

    // A missing file gives defaults. A broken file is kept as "<name>.bad" and gives defaults.
    static Config load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path) const;
};

}  // namespace wincust
