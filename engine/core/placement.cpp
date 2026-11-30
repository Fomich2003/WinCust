#include "placement.h"

#include <algorithm>

namespace wincust {

namespace {

int64_t overlap(const RECT& a, const RECT& b) {
    RECT common;
    if (!IntersectRect(&common, &a, &b)) return 0;
    return static_cast<int64_t>(common.right - common.left) * (common.bottom - common.top);
}

int64_t distance(const RECT& a, const RECT& b) {
    const int64_t dx = std::max<int64_t>({0, b.left - a.right, a.left - b.right});
    const int64_t dy = std::max<int64_t>({0, b.top - a.bottom, a.top - b.bottom});
    return dx * dx + dy * dy;
}

LONG fit(LONG start, LONG size, LONG min, LONG max) {
    return std::max(min, std::min(start, max - size));
}

}  // namespace

RECT clampToMonitors(RECT wanted, const std::vector<RECT>& monitors) {
    if (monitors.empty()) return wanted;
    const RECT* best = &monitors.front();
    for (const RECT& m : monitors) {
        const int64_t a = overlap(wanted, m);
        const int64_t b = overlap(wanted, *best);
        if (a > b || (a == b && distance(wanted, m) < distance(wanted, *best))) best = &m;
    }
    const LONG width = wanted.right - wanted.left;
    const LONG height = wanted.bottom - wanted.top;
    const LONG left = fit(wanted.left, width, best->left, best->right);
    const LONG top = fit(wanted.top, height, best->top, best->bottom);
    return {left, top, left + width, top + height};
}

bool shouldPause(const ActivityState& state) {
    return state.fullScreen || state.locked || state.displayOff;
}

std::optional<uint32_t> nextDelayMs(const WidgetPlan& plan, const SYSTEMTIME& now) {
    if (!plan.clock && !plan.fast && !plan.slow) return std::nullopt;
    if (plan.paused) return 5000u;

    uint32_t delay = UINT32_MAX;
    if (plan.clock) {
        const uint32_t intoSecond = now.wMilliseconds;
        const uint32_t intoMinute = now.wSecond * 1000u + intoSecond;
        delay = plan.clockSeconds ? 1000u - intoSecond : 60000u - intoMinute;
    }
    if (plan.fast) delay = std::min(delay, 2000u);
    if (plan.slow) delay = std::min(delay, 60000u);
    return delay;
}

std::optional<int> cpuPercent(const CpuTimes& before, const CpuTimes& after) {
    if (after.idle < before.idle || after.kernel < before.kernel || after.user < before.user) return std::nullopt;
    const uint64_t total = (after.kernel - before.kernel) + (after.user - before.user);
    if (total == 0) return std::nullopt;
    const uint64_t idle = std::min(after.idle - before.idle, total);
    return static_cast<int>((total - idle) * 100 / total);
}

}  // namespace wincust
