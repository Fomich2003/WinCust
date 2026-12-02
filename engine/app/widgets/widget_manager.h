#pragma once
#include <windows.h>

#include <array>
#include <functional>
#include <memory>

#include "config.h"
#include "music_reader.h"
#include "placement.h"
#include "widget_window.h"

namespace wincust {

// Owns the widgets and the single timer that drives them. Nothing exists and nothing runs while all are off.
// Use from the window thread only.
class WidgetManager {
public:
    using Moved = std::function<void(WidgetId id, int x, int y)>;

    // `musicMessage` is posted to `owner` when the player has answered; pass it on to onMusic().
    WidgetManager(HINSTANCE instance, HWND owner, UINT_PTR timerId, UINT musicMessage, Moved moved);
    ~WidgetManager();

    void apply(const Config& config);
    void setEditing(bool editing);
    void setHidden(bool hidden);  // the games profile shows no widgets
    void onTimer();
    void onMusic();
    void onDisplayChange();
    void setLocked(bool locked);
    void setDisplayOff(bool off);

private:
    std::unique_ptr<WidgetWindow>& window(WidgetId id) { return windows_[static_cast<size_t>(id)]; }
    bool any() const;
    void refresh();
    void arm();
    std::vector<WidgetText> lines(WidgetId id);
    std::vector<WidgetText> clockLines() const;
    std::vector<WidgetText> systemLines();
    std::vector<WidgetText> networkLines();
    std::vector<WidgetText> diskLines();
    std::vector<WidgetText> musicLines() const;
    std::vector<WidgetText> personalLines(WidgetId id) const;
    float textSize() const;

    struct Traffic {
        uint64_t received = 0;
        uint64_t sent = 0;
        uint64_t atMs = 0;
    };

    HINSTANCE instance_;
    HWND owner_;
    UINT_PTR timerId_;
    UINT musicMessage_;
    Moved moved_;
    Config config_;
    ActivityState activity_;
    bool editing_ = false;
    bool hidden_ = false;
    CpuTimes lastCpu_;
    int cpu_ = 0;
    Traffic traffic_;
    uint64_t receivedRate_ = 0;
    uint64_t sentRate_ = 0;
    uint64_t diskReadMs_ = 0;
    std::vector<WidgetText> disk_;
    std::unique_ptr<MusicReader> music_;
    std::unique_ptr<Painter> painter_;
    std::array<std::unique_ptr<WidgetWindow>, kWidgetCount> windows_;
};

}  // namespace wincust
