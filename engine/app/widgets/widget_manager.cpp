#include "widget_manager.h"

#include <shellapi.h>

#include <utility>

namespace wincust {

namespace {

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

}  // namespace

WidgetManager::WidgetManager(HINSTANCE instance, HWND owner, UINT_PTR timerId, Moved moved)
    : instance_(instance), owner_(owner), timerId_(timerId), moved_(std::move(moved)) {}

WidgetManager::~WidgetManager() {
    KillTimer(owner_, timerId_);
}

void WidgetManager::apply(const Config& config) {
    config_ = config;
    if ((config.clock.enabled || config.system.enabled) && !painter_) painter_ = std::make_unique<Painter>();

    if (!config.clock.enabled) {
        clock_.reset();
    } else {
        if (!clock_) {
            clock_ = std::make_unique<WidgetWindow>(instance_, *painter_, [this](int x, int y) { moved_(true, x, y); });
        }
        clock_->place(config.clock.x, config.clock.y);
        clock_->setEditing(editing_);
    }
    if (!config.system.enabled) {
        system_.reset();
    } else {
        if (!system_) {
            system_ = std::make_unique<WidgetWindow>(instance_, *painter_, [this](int x, int y) { moved_(false, x, y); });
            lastCpu_ = readCpu();
        }
        system_->place(config.system.x, config.system.y);
        system_->setEditing(editing_);
    }
    if (!clock_ && !system_) painter_.reset();
    refresh();
}

void WidgetManager::setEditing(bool editing) {
    editing_ = editing;
    if (clock_) clock_->setEditing(editing);
    if (system_) system_->setEditing(editing);
}

void WidgetManager::onTimer() {
    refresh();
}

void WidgetManager::onDisplayChange() {
    if (clock_) clock_->displaysChanged();
    if (system_) system_->displaysChanged();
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
    if (clock_ || system_) {
        activity_.fullScreen = fullScreenInFront();
        if (!shouldPause(activity_)) {
            if (clock_) clock_->show(clockLines());
            if (system_) system_->show(systemLines());
        }
    }
    arm();
}

void WidgetManager::arm() {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    const WidgetPlan plan{clock_ != nullptr, config_.clock.showSeconds, system_ != nullptr, shouldPause(activity_)};
    const auto delay = nextDelayMs(plan, now);
    if (delay) {
        // A little late rather than early, so the new minute has really begun.
        SetTimer(owner_, timerId_, *delay + 15, nullptr);
    } else {
        KillTimer(owner_, timerId_);
    }
}

std::vector<WidgetText> WidgetManager::clockLines() const {
    const auto& c = config_.clock;
    const float size = static_cast<float>(c.size);
    wchar_t time[64] = L"";
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, c.showSeconds ? 0 : TIME_NOSECONDS, nullptr, nullptr, time, ARRAYSIZE(time));
    std::vector<WidgetText> lines = {{time, size, true}};
    if (c.showDate) {
        const wchar_t* locale = config_.language == "uk"   ? L"uk-UA"
                                : config_.language == "en" ? L"en-US"
                                                           : LOCALE_NAME_USER_DEFAULT;
        wchar_t date[128] = L"";
        GetDateFormatEx(locale, 0, nullptr, L"dddd, d MMMM", date, ARRAYSIZE(date), nullptr);
        lines.push_back({date, std::max(14.0f, size * 0.28f), false});
    }
    return lines;
}

std::vector<WidgetText> WidgetManager::systemLines() {
    const CpuTimes now = readCpu();
    if (const auto load = cpuPercent(lastCpu_, now)) cpu_ = *load;
    lastCpu_ = now;
    MEMORYSTATUSEX memory{sizeof(memory)};
    GlobalMemoryStatusEx(&memory);
    return {{L"CPU " + std::to_wstring(cpu_) + L"%", 18, false},
            {L"RAM " + std::to_wstring(memory.dwMemoryLoad) + L"%", 18, false}};
}

}  // namespace wincust
