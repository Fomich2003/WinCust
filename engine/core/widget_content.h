#pragma once
#include <windows.h>

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace wincust {

// One piece of a widget: a line of text, a bar or a clock face. Sizes are in DIPs.
struct WidgetText {
    enum class Kind { Text, Bar, Dial };

    std::wstring text;
    float size = 16;  // text: font size; bar: length; dial: diameter
    bool light = false;
    bool mono = false;
    bool bold = false;
    Kind kind = Kind::Text;
    float value = 0;  // bar: filled part, 0..1
    float hour = 0, minute = 0, second = -1;  // dial: hand angles in degrees, second < 0 means no second hand

    bool operator==(const WidgetText&) const = default;
};

// How many looks each widget has. The UI offers the same number.
struct SkinCount {
    static constexpr int clock = 5, system = 3, network = 2, disk = 2, battery = 2, music = 2, countdown = 2, calendar = 2;
};

struct ClockFacts {
    std::wstring time, hours, minutes, weekday, date;
    int hour = 0, minute = 0, second = 0;
    bool showSeconds = false;
    bool showDate = true;
    float size = 60;
};

struct DriveFacts {
    wchar_t letter = L'C';
    uint64_t freeBytes = 0;
    uint64_t totalBytes = 0;
};

struct Hands {
    float hour, minute, second;
};
Hands handAngles(int hour, int minute, int second);  // degrees clockwise from 12

std::vector<WidgetText> clockContent(int skin, const ClockFacts& facts);
std::vector<WidgetText> systemContent(int skin, int cpu, int ram, float size);
std::vector<WidgetText> networkContent(int skin, const std::wstring& down, const std::wstring& up, float size);
std::vector<WidgetText> diskContent(int skin, const std::vector<DriveFacts>& drives, float size);
std::vector<WidgetText> batteryContent(int skin, const SYSTEM_POWER_STATUS& status, float size);
std::vector<WidgetText> musicContent(int skin, const std::wstring& title, const std::wstring& artist, bool playing,
                                     float size);
std::vector<WidgetText> countdownContent(int skin, const std::wstring& title,
                                         std::optional<std::chrono::year_month_day> target,
                                         std::chrono::year_month_day today, bool ukrainian, float size);
std::vector<WidgetText> calendarContent(int skin, std::chrono::year_month_day today, const std::wstring& weekday,
                                        const std::wstring& date, bool ukrainian, float size);

}  // namespace wincust
