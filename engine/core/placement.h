#pragma once
#include <windows.h>

#include <cstdint>
#include <optional>
#include <vector>

namespace wincust {

// Moves a rectangle so it can be seen: fully inside the monitor it overlaps most, else the nearest one.
// A rectangle larger than the monitor keeps its top-left corner visible.
RECT clampToMonitors(RECT wanted, const std::vector<RECT>& monitors);

struct ActivityState {
    bool fullScreen = false;
    bool locked = false;
    bool displayOff = false;
};
bool shouldPause(const ActivityState& state);

struct WidgetPlan {
    bool clock = false;
    bool clockSeconds = false;
    bool fast = false;  // every 2 s
    bool paused = false;
    bool slow = false;  // once a minute
};
// Milliseconds until something has to be drawn; nullopt when no timer is needed at all.
std::optional<uint32_t> nextDelayMs(const WidgetPlan& plan, const SYSTEMTIME& now);

struct CpuTimes {
    uint64_t idle = 0;
    uint64_t kernel = 0;  // includes idle
    uint64_t user = 0;
};
// Load between two readings, 0..100; nullopt when no time has passed or the counters went back.
std::optional<int> cpuPercent(const CpuTimes& before, const CpuTimes& after);

}  // namespace wincust
