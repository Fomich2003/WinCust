#include "widget_content.h"

#include <algorithm>

#include "metrics.h"

namespace wincust {

namespace {

constexpr float kBarLength = 150;

WidgetText text(std::wstring value, float size) {
    WidgetText t;
    t.text = std::move(value);
    t.size = size;
    return t;
}

WidgetText light(std::wstring value, float size) {
    WidgetText t = text(std::move(value), size);
    t.light = true;
    return t;
}

WidgetText bold(std::wstring value, float size) {
    WidgetText t = text(std::move(value), size);
    t.bold = true;
    return t;
}

WidgetText mono(std::wstring value, float size, bool isBold = false) {
    WidgetText t = text(std::move(value), size);
    t.mono = true;
    t.bold = isBold;
    return t;
}

WidgetText bar(float fraction, float scale) {
    WidgetText t;
    t.kind = WidgetText::Kind::Bar;
    t.size = kBarLength * scale;
    t.value = std::clamp(fraction, 0.0f, 1.0f);
    return t;
}

int pick(int skin, int count) {
    return skin >= 0 && skin < count ? skin : 0;
}

std::wstring upper(std::wstring value) {
    if (!value.empty()) CharUpperBuffW(value.data(), static_cast<DWORD>(value.size()));
    return value;
}

}  // namespace

Hands handAngles(int hour, int minute, int second) {
    return {static_cast<float>((hour % 12) * 30 + minute * 0.5), static_cast<float>(minute * 6 + second * 0.1),
            static_cast<float>(second * 6)};
}

std::vector<WidgetText> clockContent(int skin, const ClockFacts& f) {
    const float s = f.size;
    const float small = std::max(14.0f, s * 0.28f);
    std::vector<WidgetText> items;
    switch (pick(skin, SkinCount::clock)) {
        case 1:  // digital
            items = {mono(f.time, s * 0.85f, true)};
            if (f.showDate) items.push_back(mono(f.weekday + L", " + f.date, small));
            break;
        case 2:  // hours above minutes
            items = {bold(f.hours, s * 1.1f), light(f.minutes, s * 1.1f)};
            if (f.showDate) items.push_back(text(f.weekday + L", " + f.date, small));
            break;
        case 3: {  // analog
            WidgetText face;
            face.kind = WidgetText::Kind::Dial;
            face.size = s * 2;
            const Hands h = handAngles(f.hour, f.minute, f.second);
            face.hour = h.hour;
            face.minute = h.minute;
            face.second = f.showSeconds ? h.second : -1;
            items = {face};
            if (f.showDate) items.push_back(text(f.weekday + L", " + f.date, small));
            break;
        }
        case 4:  // wide
            items = {light(upper(f.weekday), s * 0.8f)};
            if (f.showDate) items.push_back(text(f.date, small));
            items.push_back(text(f.time, small));
            break;
        default:  // classic
            items = {light(f.time, s)};
            if (f.showDate) items.push_back(text(f.weekday + L", " + f.date, small));
    }
    return items;
}

std::vector<WidgetText> systemContent(int skin, int cpu, int ram, float size) {
    const std::wstring c = L"CPU " + std::to_wstring(cpu) + L"%";
    const std::wstring r = L"RAM " + std::to_wstring(ram) + L"%";
    switch (pick(skin, SkinCount::system)) {
        case 1:
            return {text(c, size * 0.8f), bar(cpu / 100.0f, size / 18), text(r, size * 0.8f), bar(ram / 100.0f, size / 18)};
        case 2:
            return {text(c + L" · " + r, size)};
        default:
            return {text(c, size), text(r, size)};
    }
}

std::vector<WidgetText> networkContent(int skin, const std::wstring& down, const std::wstring& up, float size) {
    if (pick(skin, SkinCount::network) == 1) return {text(L"↓ " + down + L"   ↑ " + up, size)};
    return {text(L"↓ " + down, size), text(L"↑ " + up, size)};
}

std::vector<WidgetText> diskContent(int skin, const std::vector<DriveFacts>& drives, float size) {
    std::vector<WidgetText> items;
    for (const DriveFacts& d : drives) {
        items.push_back(text(formatDisk(d.letter, d.freeBytes, d.totalBytes), size));
        if (pick(skin, SkinCount::disk) == 1) {
            const float used = d.totalBytes == 0 ? 0.0f : 1.0f - static_cast<float>(d.freeBytes) / d.totalBytes;
            items.push_back(bar(used, size / 18));
        }
    }
    if (items.empty()) items.push_back(text(L"-", size));
    return items;
}

std::vector<WidgetText> batteryContent(int skin, const SYSTEM_POWER_STATUS& status, float size) {
    std::vector<WidgetText> items = {text(batteryText(status), size)};
    const bool known = status.BatteryLifePercent <= 100 && (status.BatteryFlag == 255 || !(status.BatteryFlag & 128));
    if (pick(skin, SkinCount::battery) == 1 && known) items.push_back(bar(status.BatteryLifePercent / 100.0f, size / 18));
    return items;
}

std::vector<WidgetText> musicContent(int skin, const std::wstring& title, const std::wstring& artist, bool playing,
                                     float size) {
    if (title.empty()) return {text(L"♪", size)};
    const std::wstring mark = playing ? L"♪ " : L"‖ ";
    if (pick(skin, SkinCount::music) == 1) {
        return {text(mark + shorten(artist.empty() ? title : title + L" — " + artist, 50), size)};
    }
    std::vector<WidgetText> items = {text(mark + shorten(title, 40), size)};
    if (!artist.empty()) items.push_back(text(shorten(artist, 40), size * 0.78f));
    return items;
}

std::vector<WidgetText> countdownContent(int skin, const std::wstring& title,
                                         std::optional<std::chrono::year_month_day> target,
                                         std::chrono::year_month_day today, bool ukrainian, float size) {
    if (!target) return {text(ukrainian ? L"Вкажи дату" : L"Set a date", size)};
    if (pick(skin, SkinCount::countdown) == 1) {
        const int days = static_cast<int>((std::chrono::sys_days{*target} - std::chrono::sys_days{today}).count());
        if (days >= 0) {
            std::wstring caption = ukrainian ? L"дн. до" : L"days to";
            if (!title.empty()) caption += (ukrainian ? L": " : L" ") + title;
            return {light(std::to_wstring(days), size * 3), text(caption, size * 0.8f)};
        }
    }
    return {text(countdownText(title, *target, today, ukrainian), size)};
}

std::vector<WidgetText> calendarContent(int skin, std::chrono::year_month_day today, const std::wstring& weekday,
                                        const std::wstring& date, bool ukrainian, float size) {
    if (pick(skin, SkinCount::calendar) == 1) {
        return {light(std::to_wstring(static_cast<unsigned>(today.day())), size * 3), text(weekday + L", " + date, size)};
    }
    std::vector<WidgetText> items;
    for (const std::wstring& line : calendarLines(today, ukrainian)) items.push_back(mono(line, size * 0.8f));
    items.front().mono = false;
    return items;
}

}  // namespace wincust
