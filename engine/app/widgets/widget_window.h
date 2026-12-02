#pragma once
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <functional>
#include <string>
#include <vector>

namespace wincust {

struct WidgetText {
    std::wstring text;
    float size = 16;  // in DIPs
    bool light = false;
    bool mono = false;  // fixed-width font, for the calendar
    bool operator==(const WidgetText&) const = default;
};

struct WidgetLook {
    float r = 1, g = 1, b = 1;  // text color
    int background = 0;         // 0 none, 1 dark, 2 light
    float opacity = 0.6f;
    std::wstring font = L"Segoe UI";
    bool operator==(const WidgetLook&) const = default;
};

// Shared drawing objects, created once when the first widget appears. Drawing is done on the CPU:
// no graphics driver is loaded and the GPU stays free.
struct Painter {
    Microsoft::WRL::ComPtr<ID2D1Factory> d2d;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwrite;
    Microsoft::WRL::ComPtr<ID2D1DCRenderTarget> target;

    bool ready();
};

// A borderless text widget at desktop level. Mouse clicks pass through it except while editing.
class WidgetWindow {
public:
    using Moved = std::function<void(int x, int y)>;

    static constexpr wchar_t kClassName[] = L"WinCustWidget";

    WidgetWindow(HINSTANCE instance, Painter& painter, Moved moved);
    ~WidgetWindow();
    WidgetWindow(const WidgetWindow&) = delete;
    WidgetWindow& operator=(const WidgetWindow&) = delete;

    void place(int x, int y);
    void setEditing(bool editing);
    void setLook(const WidgetLook& look);
    // Redraws only when the content differs from what is on screen.
    void show(std::vector<WidgetText> lines);
    void displaysChanged();

private:
    static LRESULT CALLBACK proc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handle(UINT message, WPARAM wParam, LPARAM lParam);
    void draw();

    Painter& painter_;
    Moved moved_;
    HWND window_ = nullptr;
    int x_ = 0;
    int y_ = 0;
    bool editing_ = false;
    std::vector<WidgetText> lines_;
    WidgetLook look_;
};

}  // namespace wincust
