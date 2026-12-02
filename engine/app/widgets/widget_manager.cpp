#include <winsock2.h>
#include <ws2tcpip.h>  // netioapi.h is empty without it
#include <windows.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <shellapi.h>

#include <algorithm>
#include <utility>

#include "metrics.h"
#include "text.h"
#include "widget_manager.h"

namespace wincust {

namespace {

constexpr float kTextSize = 18;
constexpr uint64_t kDiskEveryMs = 60000;

bool fullScreenInFront() {
    QUERY_USER_NOTIFICATION_STATE state{};
    if (FAILED(SHQueryUserNotificationState(&state))) return false;
    return state == QUNS_BUSY || state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE;
}

uint64_t toNumber(const FILETIME& t) {
    return (static_cast<uint64_t>(t.dwHighDateTime) << 32) | t.dwLowDateTime;
}

CpuTimes readCpu() {
    FILETIME idle{};
    FILETIME kernel{};
    FILETIME user{};
    GetSystemTimes(&idle, &kernel, &user);
    return {toNumber(idle), toNumber(kernel), toNumber(user)};
}

// Bytes through the real adapters that are up. Virtual ones would count the same traffic twice.
bool readTraffic(uint64_t& received, uint64_t& sent) {
    MIB_IF_TABLE2* table = nullptr;
    if (GetIfTable2(&table) != NO_ERROR) return false;
    received = 0;
    sent = 0;
    for (ULONG i = 0; i < table->NumEntries; ++i) {
        const MIB_IF_ROW2& row = table->Table[i];
        const auto& flags = row.InterfaceAndOperStatusFlags;
        if (!flags.HardwareInterface || flags.FilterInterface || row.OperStatus != IfOperStatusUp) continue;
        received += row.InOctets;
        sent += row.OutOctets;
    }
    FreeMibTable(table);
    return true;
}

}  // namespace

WidgetManager::WidgetManager(HINSTANCE instance, HWND owner, UINT_PTR timerId, UINT musicMessage, Moved moved)
    : instance_(instance), owner_(owner), timerId_(timerId), musicMessage_(musicMessage), moved_(std::move(moved)) {}

WidgetManager::~WidgetManager() {
    KillTimer(owner_, timerId_);
}

bool WidgetManager::any() const {
    return std::any_of(windows_.begin(), windows_.end(), [](const auto& w) { return w != nullptr; });
}

void WidgetManager::apply(const Config& config) {
    config_ = config;
    static const wchar_t* const kFonts[] = {L"Segoe UI", L"Bahnschrift", L"Cascadia Mono", L"Georgia"};
    WidgetLook look;
    const unsigned rgb = std::stoul(config.style.color.substr(1), nullptr, 16);
    look.r = ((rgb >> 16) & 0xFF) / 255.0f;
    look.g = ((rgb >> 8) & 0xFF) / 255.0f;
    look.b = (rgb & 0xFF) / 255.0f;
    look.background = config.style.background;
    look.opacity = config.style.opacity / 100.0f;
    look.font = kFonts[std::clamp(config.style.font, 0, 3)];
    for (const WidgetId id : kAllWidgets) {
        const WidgetPlace place = config.place(id);
        auto& slot = window(id);
        if (!place.enabled || hidden_) {
            slot.reset();
            continue;
        }
        if (!painter_) painter_ = std::make_unique<Painter>();
        if (!slot) {
            slot = std::make_unique<WidgetWindow>(instance_, *painter_, [this, id](int x, int y) { moved_(id, x, y); });
            if (id == WidgetId::System) lastCpu_ = readCpu();
            if (id == WidgetId::Network) traffic_ = {};
            if (id == WidgetId::Disk) diskReadMs_ = 0;
        }
        slot->place(place.x, place.y);
        slot->setEditing(editing_);
        slot->setLook(look);
    }
    if (window(WidgetId::Music) && !music_) music_ = std::make_unique<MusicReader>(owner_, musicMessage_);
    if (!window(WidgetId::Music)) music_.reset();
    if (!any()) painter_.reset();
    refresh();
}

void WidgetManager::setEditing(bool editing) {
    editing_ = editing;
    for (const auto& w : windows_) {
        if (w) w->setEditing(editing);
    }
}

void WidgetManager::setHidden(bool hidden) {
    if (hidden == hidden_) return;
    hidden_ = hidden;
    apply(config_);
}

void WidgetManager::onTimer() {
    refresh();
}

void WidgetManager::onMusic() {
    if (window(WidgetId::Music) && !shouldPause(activity_)) window(WidgetId::Music)->show(lines(WidgetId::Music));
}

void WidgetManager::onDisplayChange() {
    for (const auto& w : windows_) {
        if (w) w->displaysChanged();
    }
}

void WidgetManager::setLocked(bool locked) {
    activity_.locked = locked;
    refresh();
}

void WidgetManager::setDisplayOff(bool off) {
    activity_.displayOff = off;
    refresh();
}

void WidgetManager::refresh() {
    if (any()) {
        activity_.fullScreen = fullScreenInFront();
        if (!shouldPause(activity_)) {
            if (music_) music_->request();
            for (const WidgetId id : kAllWidgets) {
                if (window(id)) window(id)->show(lines(id));
            }
        }
    }
    arm();
}

void WidgetManager::arm() {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    const WidgetPlan plan{window(WidgetId::Clock) != nullptr, config_.clock.showSeconds,
                          window(WidgetId::System) || window(WidgetId::Network) || window(WidgetId::Music),
                          shouldPause(activity_),
                          window(WidgetId::Disk) || window(WidgetId::Battery) || window(WidgetId::Notes) ||
                              window(WidgetId::Countdown) || window(WidgetId::Calendar)};
    const auto delay = nextDelayMs(plan, now);
    if (delay) {
        // A little late rather than early, so the new minute has really begun.
        SetTimer(owner_, timerId_, *delay + 15, nullptr);
    } else {
        KillTimer(owner_, timerId_);
    }
}

std::vector<WidgetText> WidgetManager::lines(WidgetId id) {
    const WidgetSkins& skin = config_.skins;
    switch (id) {
        case WidgetId::Clock:
            return clockContent(skin.clock, clockFacts());
        case WidgetId::System: {
            const CpuTimes now = readCpu();
            if (const auto load = cpuPercent(lastCpu_, now)) cpu_ = *load;
            lastCpu_ = now;
            MEMORYSTATUSEX memory{sizeof(memory)};
            GlobalMemoryStatusEx(&memory);
            return systemContent(skin.system, cpu_, static_cast<int>(memory.dwMemoryLoad), textSize());
        }
        case WidgetId::Network:
            readNetwork();
            return networkContent(skin.network, formatRate(receivedRate_), formatRate(sentRate_), textSize());
        case WidgetId::Disk:
            readDisks();
            return diskContent(skin.disk, drives_, textSize());
        case WidgetId::Battery: {
            SYSTEM_POWER_STATUS status{};
            if (!GetSystemPowerStatus(&status)) status.BatteryFlag = status.BatteryLifePercent = 255;
            return batteryContent(skin.battery, status, textSize());
        }
        case WidgetId::Music: {
            const NowPlaying now = music_ ? music_->current() : NowPlaying{};
            return musicContent(skin.music, now.title, now.artist, now.playing, textSize());
        }
        case WidgetId::Notes:
            return noteLines();
        case WidgetId::Countdown:
            return countdownContent(skin.countdown, toWide(config_.countdownTitle), parseDate(config_.countdownDate), today(),
                                    ukrainian(), textSize());
        case WidgetId::Calendar: {
            const ClockFacts facts = clockFacts();
            return calendarContent(skin.calendar, today(), facts.weekday, facts.date, ukrainian(), textSize());
        }
    }
    return {};
}

float WidgetManager::textSize() const {
    return kTextSize * static_cast<float>(config_.style.scale) / 100.0f;
}

bool WidgetManager::ukrainian() const {
    if (!config_.language.empty()) return config_.language == "uk";
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_UKRAINIAN;
}

std::chrono::year_month_day WidgetManager::today() const {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    return {std::chrono::year{now.wYear}, std::chrono::month{now.wMonth}, std::chrono::day{now.wDay}};
}

ClockFacts WidgetManager::clockFacts() const {
    const auto& c = config_.clock;
    SYSTEMTIME now{};
    GetLocalTime(&now);
    const wchar_t* locale = config_.language == "uk"   ? L"uk-UA"
                            : config_.language == "en" ? L"en-US"
                                                       : LOCALE_NAME_USER_DEFAULT;
    const auto format = [&](const wchar_t* pattern, bool isTime) {
        wchar_t out[128] = L"";
        if (isTime) {
            GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &now, pattern, out, ARRAYSIZE(out));
        } else {
            GetDateFormatEx(locale, 0, &now, pattern, out, ARRAYSIZE(out), nullptr);
        }
        return std::wstring(out);
    };
    ClockFacts f;
    wchar_t time[64] = L"";
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, c.showSeconds ? 0 : TIME_NOSECONDS, &now, nullptr, time, ARRAYSIZE(time));
    f.time = time;
    f.hours = format(L"HH", true);
    f.minutes = format(L"mm", true);
    f.weekday = format(L"dddd", false);
    f.date = format(L"d MMMM", false);
    f.hour = now.wHour;
    f.minute = now.wMinute;
    f.second = now.wSecond;
    f.showSeconds = c.showSeconds;
    f.showDate = c.showDate;
    f.size = static_cast<float>(c.size);  // the clock has its own size; the other widgets follow the style scale
    return f;
}

std::vector<WidgetText> WidgetManager::noteLines() const {
    const std::wstring text = toWide(config_.notesText);
    if (text.empty()) return {{ukrainian() ? L"Нотатка" : L"Note", textSize()}};
    std::vector<WidgetText> result;
    size_t from = 0;
    while (result.size() < 8) {
        const size_t end = text.find(L'\n', from);
        result.push_back({shorten(text.substr(from, end - from), 40), textSize()});
        if (end == std::wstring::npos) break;
        from = end + 1;
    }
    return result;
}

void WidgetManager::readNetwork() {
    Traffic now;
    now.atMs = GetTickCount64();
    // With the clock showing seconds this runs every second; a too short interval would make the numbers jump.
    if (now.atMs - traffic_.atMs < 900 || !readTraffic(now.received, now.sent)) return;
    if (traffic_.atMs != 0) {
        const uint64_t elapsed = now.atMs - traffic_.atMs;
        receivedRate_ = bytesPerSecond(traffic_.received, now.received, elapsed).value_or(0);
        sentRate_ = bytesPerSecond(traffic_.sent, now.sent, elapsed).value_or(0);
    }
    traffic_ = now;
}

void WidgetManager::readDisks() {
    const uint64_t now = GetTickCount64();
    if (diskReadMs_ != 0 && now - diskReadMs_ < kDiskEveryMs) return;  // asking often could wake a sleeping disk
    diskReadMs_ = now;
    drives_.clear();
    const DWORD drives = GetLogicalDrives();
    for (int i = 0; i < 26; ++i) {
        if (!(drives & (1u << i))) continue;
        const wchar_t letter = static_cast<wchar_t>(L'A' + i);
        const std::wstring root = std::wstring(1, letter) + L":\\";
        if (GetDriveTypeW(root.c_str()) != DRIVE_FIXED) continue;
        ULARGE_INTEGER freeBytes{};
        ULARGE_INTEGER totalBytes{};
        if (!GetDiskFreeSpaceExW(root.c_str(), &freeBytes, &totalBytes, nullptr)) continue;
        drives_.push_back({letter, freeBytes.QuadPart, totalBytes.QuadPart});
    }
}

}  // namespace wincust
