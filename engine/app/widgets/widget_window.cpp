#include "widget_window.h"

#include <algorithm>
#include <cmath>
#include <math.h>
#include <utility>

#include "placement.h"

namespace wincust {

namespace {

using Microsoft::WRL::ComPtr;

constexpr float kPadding = 12;
constexpr DWORD kExStyle = WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;

BOOL CALLBACK addMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM out) {
    MONITORINFO info{sizeof(info)};
    if (GetMonitorInfoW(monitor, &info)) reinterpret_cast<std::vector<RECT>*>(out)->push_back(info.rcWork);
    return TRUE;
}

std::vector<RECT> workAreas() {
    std::vector<RECT> areas;
    EnumDisplayMonitors(nullptr, nullptr, addMonitor, reinterpret_cast<LPARAM>(&areas));
    return areas;
}

}  // namespace

bool Painter::ready() {
    if (target) return true;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d.ReleaseAndGetAddressOf()))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(dwrite.ReleaseAndGetAddressOf())))) {
        return false;
    }
    const auto properties = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    return SUCCEEDED(d2d->CreateDCRenderTarget(&properties, target.ReleaseAndGetAddressOf()));
}

WidgetWindow::WidgetWindow(HINSTANCE instance, Painter& painter, Moved moved)
    : painter_(painter), moved_(std::move(moved)) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_SIZEALL);
    wc.lpszClassName = kClassName;
    RegisterClassW(&wc);  // fails harmlessly for the second widget
    window_ = CreateWindowExW(kExStyle | WS_EX_TRANSPARENT, kClassName, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr,
                              instance, this);
}

WidgetWindow::~WidgetWindow() {
    if (window_) {
        SetWindowLongPtrW(window_, GWLP_USERDATA, 0);
        DestroyWindow(window_);
    }
}

void WidgetWindow::place(int x, int y) {
    if (x == x_ && y == y_) return;
    x_ = x;
    y_ = y;
    if (!lines_.empty()) draw();
}

void WidgetWindow::setEditing(bool editing) {
    if (editing == editing_) return;
    editing_ = editing;
    SetWindowLongPtrW(window_, GWL_EXSTYLE, kExStyle | (editing ? 0 : WS_EX_TRANSPARENT));
    if (!lines_.empty()) draw();
}

void WidgetWindow::setLook(const WidgetLook& look) {
    if (look == look_) return;
    look_ = look;
    if (!lines_.empty()) draw();
}

void WidgetWindow::show(std::vector<WidgetText> lines) {
    if (lines == lines_) return;
    lines_ = std::move(lines);
    draw();
}

void WidgetWindow::displaysChanged() {
    if (!lines_.empty()) draw();
}

void WidgetWindow::draw() {
    if (!window_ || !painter_.ready()) return;
    const float scale = static_cast<float>(GetDpiForWindow(window_)) / 96.0f;
    const float padding = kPadding * scale;

    struct Line {
        ComPtr<IDWriteTextLayout> layout;  // empty for bars and clock faces
        float height;
        const WidgetText* item;
    };
    std::vector<Line> layouts;
    float width = 0;
    float height = 0;
    for (const WidgetText& line : lines_) {
        if (line.kind == WidgetText::Kind::Bar) {
            width = std::max(width, line.size * scale);
            height += 12 * scale;
            layouts.push_back({nullptr, 12 * scale, &line});
            continue;
        }
        if (line.kind == WidgetText::Kind::Dial) {
            width = std::max(width, line.size * scale);
            height += line.size * scale + 6 * scale;
            layouts.push_back({nullptr, line.size * scale + 6 * scale, &line});
            continue;
        }
        const DWRITE_FONT_WEIGHT weight = line.bold    ? DWRITE_FONT_WEIGHT_SEMI_BOLD
                                          : line.light ? DWRITE_FONT_WEIGHT_LIGHT
                                                       : DWRITE_FONT_WEIGHT_NORMAL;
        ComPtr<IDWriteTextFormat> format;
        if (FAILED(painter_.dwrite->CreateTextFormat(line.mono ? L"Cascadia Mono" : look_.font.c_str(), nullptr, weight,
                                                     DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                                     line.size * scale, L"", &format))) {
            return;
        }
        format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        ComPtr<IDWriteTextLayout> layout;
        if (FAILED(painter_.dwrite->CreateTextLayout(line.text.c_str(), static_cast<UINT32>(line.text.size()), format.Get(),
                                                     4096, 4096, &layout))) {
            return;
        }
        DWRITE_TEXT_METRICS metrics{};
        if (FAILED(layout->GetMetrics(&metrics))) return;
        width = std::max(width, metrics.width);
        height += metrics.height;
        layouts.push_back({layout, metrics.height, &line});
    }
    const LONG w = static_cast<LONG>(std::ceil(width + 2 * padding));
    const LONG h = static_cast<LONG>(std::ceil(height + 2 * padding));

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    const HDC dc = CreateCompatibleDC(nullptr);
    const HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dc || !bitmap) {
        if (bitmap) DeleteObject(bitmap);
        if (dc) DeleteDC(dc);
        return;
    }
    const HGDIOBJ old = SelectObject(dc, bitmap);
    const RECT bounds{0, 0, w, h};
    auto& target = painter_.target;
    HRESULT result = target->BindDC(dc, &bounds);
    if (SUCCEEDED(result)) {
        ComPtr<ID2D1SolidColorBrush> brush;
        target->BeginDraw();
        target->Clear(D2D1::ColorF(0, 0, 0, 0));
        result = target->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &brush);
        if (SUCCEEDED(result)) {
            if (look_.background != 0 && !editing_) {
                const float shade = look_.background == 2 ? 1.0f : 0.0f;
                brush->SetColor(D2D1::ColorF(shade, shade, shade, look_.opacity));
                target->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(0, 0, static_cast<float>(w), static_cast<float>(h)),
                                                               10 * scale, 10 * scale),
                                             brush.Get());
            }
            if (editing_) {
                brush->SetColor(D2D1::ColorF(0, 0, 0, 0.45f));
                target->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(0, 0, static_cast<float>(w), static_cast<float>(h)),
                                                               10 * scale, 10 * scale),
                                             brush.Get());
            }
            target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);  // ClearType needs an opaque background
            float y = padding;
            const D2D1_COLOR_F ink = D2D1::ColorF(look_.r, look_.g, look_.b, 1.0f);
            for (const Line& line : layouts) {
                const WidgetText& item = *line.item;
                if (item.kind == WidgetText::Kind::Bar) {
                    const float length = item.size * scale;
                    const D2D1_RECT_F track = D2D1::RectF(padding, y + 3 * scale, padding + length, y + 9 * scale);
                    brush->SetColor(D2D1::ColorF(look_.r, look_.g, look_.b, 0.25f));
                    target->FillRoundedRectangle(D2D1::RoundedRect(track, 3 * scale, 3 * scale), brush.Get());
                    D2D1_RECT_F fill = track;
                    fill.right = track.left + length * item.value;
                    brush->SetColor(ink);
                    if (item.value > 0) target->FillRoundedRectangle(D2D1::RoundedRect(fill, 3 * scale, 3 * scale), brush.Get());
                    y += line.height;
                    continue;
                }
                if (item.kind == WidgetText::Kind::Dial) {
                    const float r = item.size * scale / 2;
                    const D2D1_POINT_2F c = D2D1::Point2F(padding + r, y + r);
                    brush->SetColor(D2D1::ColorF(look_.r, look_.g, look_.b, 0.35f));
                    target->DrawEllipse(D2D1::Ellipse(c, r - scale, r - scale), brush.Get(), 1.5f * scale);
                    brush->SetColor(ink);
                    for (int tick = 0; tick < 12; ++tick) {
                        const float a = tick * 3.14159265f / 6;
                        const float inner = tick % 3 == 0 ? r * 0.78f : r * 0.86f;
                        target->DrawLine(D2D1::Point2F(c.x + inner * sinf(a), c.y - inner * cosf(a)),
                                         D2D1::Point2F(c.x + r * 0.92f * sinf(a), c.y - r * 0.92f * cosf(a)), brush.Get(),
                                         1.5f * scale);
                    }
                    const auto hand = [&](float degrees, float length, float thickness) {
                        const float a = degrees * 3.14159265f / 180;
                        target->DrawLine(c, D2D1::Point2F(c.x + length * sinf(a), c.y - length * cosf(a)), brush.Get(),
                                         thickness);
                    };
                    hand(item.hour, r * 0.5f, 3.5f * scale);
                    hand(item.minute, r * 0.75f, 2.5f * scale);
                    if (item.second >= 0) hand(item.second, r * 0.85f, 1.0f * scale);
                    target->FillEllipse(D2D1::Ellipse(c, 3 * scale, 3 * scale), brush.Get());
                    y += line.height;
                    continue;
                }
                if (look_.background == 0) {
                    brush->SetColor(D2D1::ColorF(0, 0, 0, 0.55f));  // shadow, so the text is readable on any wallpaper
                    target->DrawTextLayout(D2D1::Point2F(padding + scale, y + scale), line.layout.Get(), brush.Get());
                }
                brush->SetColor(D2D1::ColorF(look_.r, look_.g, look_.b, 1.0f));
                target->DrawTextLayout(D2D1::Point2F(padding, y), line.layout.Get(), brush.Get());
                y += line.height;
            }
        }
        const HRESULT end = target->EndDraw();
        if (SUCCEEDED(result)) result = end;
    }
    if (result == D2DERR_RECREATE_TARGET) target.Reset();  // recreated at the next draw

    if (SUCCEEDED(result)) {
        // The saved place is kept as it is, so the widget returns when its monitor does.
        const RECT place = clampToMonitors({x_, y_, x_ + w, y_ + h}, workAreas());
        POINT at{place.left, place.top};
        POINT from{0, 0};
        SIZE size{w, h};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(window_, nullptr, &at, &size, dc, &from, 0, &blend, ULW_ALPHA);
        if (!IsWindowVisible(window_)) {
            SetWindowPos(window_, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }
    }
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

LRESULT CALLBACK WidgetWindow::proc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        static_cast<WidgetWindow*>(create->lpCreateParams)->window_ = window;
    }
    auto* self = reinterpret_cast<WidgetWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return self ? self->handle(message, wParam, lParam) : DefWindowProcW(window, message, wParam, lParam);
}

LRESULT WidgetWindow::handle(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_WINDOWPOSCHANGING:
            // Always below normal windows.
            reinterpret_cast<WINDOWPOS*>(lParam)->hwndInsertAfter = HWND_BOTTOM;
            return 0;
        case WM_NCHITTEST:
            return editing_ ? HTCAPTION : HTTRANSPARENT;
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_EXITSIZEMOVE: {
            RECT place{};
            if (GetWindowRect(window_, &place)) {
                x_ = place.left;
                y_ = place.top;
                moved_(x_, y_);
            }
            return 0;
        }
        case WM_DPICHANGED:
            if (!lines_.empty()) draw();
            return 0;
        default:
            return DefWindowProcW(window_, message, wParam, lParam);
    }
}

}  // namespace wincust
