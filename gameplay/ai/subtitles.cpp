#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <algorithm>
#include "subtitles.h"

namespace spirit {
namespace {
constexpr wchar_t className[] = L"Vendor.SpiritSubtitle";
constexpr COLORREF key = RGB(0, 255, 0);
constexpr double lifetime = 4.8;
}

// Owned, non-activating window. No keyboard hook, input field or engine renderer.
struct Subtitles::Impl {
    HWND owner = nullptr;
    HWND view = nullptr;
    std::wstring text;
    double age = lifetime;
    int lastAlpha = -1;
    RECT last{};

    ~Impl() {
        if (view && IsWindow(view)) DestroyWindow(view);
    }

    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_NCHITTEST) return HTTRANSPARENT;
        if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
        if (msg == WM_ERASEBKGND) return 1;
        if (msg == WM_PAINT) {
            auto self = reinterpret_cast<Impl*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            PAINTSTRUCT ps{};
            auto dc = BeginPaint(hwnd, &ps);
            RECT rect{};
            GetClientRect(hwnd, &rect);
            SetDCBrushColor(dc, key);
            FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            if (self) self->paint(dc, rect);
            EndPaint(hwnd, &ps);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    void paint(HDC dc, RECT rect) const {
        const int size = std::max(14, int(rect.bottom / 2));
        HFONT font = CreateFontW(-size, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Microsoft YaHei UI");
        auto old = SelectObject(dc, font);
        SetBkMode(dc, TRANSPARENT);
        SIZE extent{};
        GetTextExtentPoint32W(dc, text.c_str(), int(text.size()), &extent);
        const int margin = std::max(0, int((rect.right - extent.cx) / 2) - size);
        auto brush = CreateSolidBrush(RGB(19, 17, 19));
        auto prev = SelectObject(dc, brush);
        auto pen = SelectObject(dc, GetStockObject(NULL_PEN));
        RoundRect(dc, margin, 0, rect.right - margin, rect.bottom, 8, 8);
        SelectObject(dc, pen);
        SelectObject(dc, prev);
        DeleteObject(brush);
        SetTextColor(dc, RGB(245, 233, 216));
        DrawTextW(dc, text.c_str(), -1, &rect, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
        SelectObject(dc, old);
        DeleteObject(font);
    }

    void hide() {
        if (view && IsWindowVisible(view)) ShowWindow(view, SW_HIDE);
    }

    void layout() {
        if (!owner) owner = GetActiveWindow();
        if (!owner || !IsWindowVisible(owner) || IsIconic(owner)) {
            hide();
            return;
        }
        if (!view) {
            WNDCLASSW wc{};
            wc.hInstance = GetModuleHandleW(nullptr);
            wc.lpszClassName = className;
            wc.lpfnWndProc = proc;
            if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return;
            view = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED |
                                   WS_EX_TRANSPARENT, className, L"", WS_POPUP,
                                   0, 0, 0, 0, owner, nullptr, wc.hInstance, nullptr);
            if (!view) return;
            SetWindowLongPtrW(view, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        }
        RECT client{};
        POINT origin{};
        if (!GetClientRect(owner, &client) || !ClientToScreen(owner, &origin)) return;
        int width = int(client.right * .92);
        int size = std::clamp(int(client.bottom / 30), 18, 40);
        size = std::min(size, std::max(14, width / (int(text.size()) + 2)));
        int x = origin.x + (client.right - width) / 2;
        int y = origin.y + int(client.bottom * .84) - size;
        RECT bounds{x, y, x + width, y + 2 * size};
        if (!EqualRect(&last, &bounds)) {
            SetWindowPos(view, nullptr, x, y, width, size * 2, SWP_NOACTIVATE | SWP_NOZORDER);
            last = bounds;
            InvalidateRect(view, nullptr, FALSE);
        }
        const double fade = std::clamp(std::min(age / .4, (lifetime - age) / .7), 0., 1.);
        const int alpha = int(fade * 226);
        if (alpha != lastAlpha) {
            SetLayeredWindowAttributes(view, key, BYTE(alpha), LWA_COLORKEY | LWA_ALPHA);
            lastAlpha = alpha;
        }
        if (!IsWindowVisible(view)) ShowWindow(view, SW_SHOWNOACTIVATE);
    }
};

Subtitles::Subtitles() : impl(std::make_unique<Impl>()) {}
Subtitles::~Subtitles() = default;

void Subtitles::show(const std::string& utf8) {
    const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
                                         int(utf8.size()), nullptr, 0);
    if (!count) return;
    impl->text.resize(count);
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), int(utf8.size()), impl->text.data(), count);
    impl->age = 0;
    if (impl->view) InvalidateRect(impl->view, nullptr, FALSE);
    impl->layout();
}
void Subtitles::clear() {
    impl->age = lifetime;
    impl->hide();
}
void Subtitles::update(double seconds) {
    if (impl->age >= lifetime) return;
    impl->age += seconds;
    if (impl->age >= lifetime) clear();
    else impl->layout();
}
} // namespace spirit
