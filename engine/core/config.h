#pragma once
#include <filesystem>
#include <cstdint>
#include <iterator>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "widget_content.h"

namespace wincust {

enum class WidgetId { Clock, System, Network, Disk, Battery, Music, Notes, Countdown, Calendar };
inline constexpr WidgetId kAllWidgets[] = {WidgetId::Clock, WidgetId::System, WidgetId::Network,
                                           WidgetId::Disk,  WidgetId::Battery, WidgetId::Music,
                                           WidgetId::Notes, WidgetId::Countdown, WidgetId::Calendar};
inline constexpr size_t kWidgetCount = std::size(kAllWidgets);

struct WidgetPlace {
    bool enabled = false;
    int x = 100;
    int y = 100;
    bool operator==(const WidgetPlace&) const = default;
};

// How all widgets look.
struct WidgetStyle {
    std::string color = "#FFFFFF";  // #RRGGBB
    int background = 0;             // 0 none, 1 dark, 2 light
    int opacity = 60;               // of the background, 0..100
    int font = 0;                   // 0 Segoe UI, 1 Bahnschrift, 2 Cascadia Mono, 3 Georgia
    int scale = 100;                // text size of the small widgets, 70..160 %
    bool operator==(const WidgetStyle&) const = default;
};

// Which look each widget uses (see SkinCount).
struct WidgetSkins {
    int clock = 0, system = 0, network = 0, disk = 0, battery = 0, music = 0, countdown = 0, calendar = 0;
    bool operator==(const WidgetSkins&) const = default;
};

// A look the user saved: Windows settings plus widgets.
struct SavedLook {
    std::string name;
    std::map<std::string, uint32_t> settings;  // only allowlisted ids with valid values
    nlohmann::json widgets;                    // as written by Config::widgetsJson()
    bool operator==(const SavedLook&) const = default;
};

inline constexpr size_t kMaxSavedLooks = 20;

inline constexpr const char* kLanguages[] = {"uk", "en", "pl", "de", "es", "fr"};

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

    std::string language;  // "", or one of kLanguages; empty means follow Windows
    bool wizardDone = false;
    Clock clock;
    WidgetPlace system{false, 100, 260};
    WidgetPlace network{false, 100, 340};
    WidgetPlace disk{false, 100, 420};
    WidgetPlace battery{false, 100, 500};
    WidgetPlace music{false, 100, 560};
    WidgetPlace notes{false, 400, 100};
    WidgetPlace countdown{false, 400, 300};
    WidgetPlace calendar{false, 400, 380};
    WidgetStyle style;
    WidgetSkins skins;
    std::string notesText;       // up to 300 characters
    std::string countdownTitle;  // up to 40 characters
    std::string countdownDate;   // YYYY-MM-DD or empty
    std::vector<SavedLook> myLooks;
    bool musicOnline = false;  // the Music tab may go online
    std::string musicCountry = "ua";
    bool restoreOffered = false;  // the restore point was offered before the first change

    bool operator==(const Config&) const = default;

    WidgetPlace place(WidgetId id) const;
    void move(WidgetId id, int x, int y);

    // Unknown keys are ignored, wrong types keep the default, numbers are clamped.
    static Config fromJson(const nlohmann::json& root);
    nlohmann::json toJson() const;
    // Only the widget part: what a saved look carries.
    nlohmann::json widgetsJson() const;

    // A missing file gives defaults. A broken file is kept as "<name>.bad" and gives defaults.
    static Config load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path) const;
};

}  // namespace wincust
