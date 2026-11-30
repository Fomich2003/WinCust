#pragma once
#include <windows.h>

#include <functional>
#include <memory>

#include "config.h"
#include "placement.h"
#include "widget_window.h"

namespace wincust {

// Owns the widgets and the single timer that drives them. Nothing exists and nothing runs while all are off.
// Use from the window thread only.
class WidgetManager {
public:
    using Moved = std::function<void(bool clock, int x, int y)>;

    WidgetManager(HINSTANCE instance, HWND owner, UINT_PTR timerId, Moved moved);
    ~WidgetManager();

    void apply(const Config& config);
    void setEditing(bool editing);
    void onTimer();
    void onDisplayChange();
    void setLocked(bool locked);
    void setDisplayOff(bool off);

private:
    void refresh();
    void arm();
    std::vector<WidgetText> clockLines() const;
    std::vector<WidgetText> systemLines();

    HINSTANCE instance_;
    HWND owner_;
    UINT_PTR timerId_;
    Moved moved_;
    Config config_;
    ActivityState activity_;
    bool editing_ = false;
    CpuTimes lastCpu_;
    int cpu_ = 0;
    std::unique_ptr<Painter> painter_;
    std::unique_ptr<WidgetWindow> clock_;
    std::unique_ptr<WidgetWindow> system_;
};

}  // namespace wincust
