#include "mutator_alert_window.h"
#include "config.h"
#include "texture_loader.h"
#include <utility>
#include <algorithm>

static std::wstring Utf8ToWide(const std::string& str) {
    if (str.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, nullptr, 0);
    if (len <= 0) return L"";
    std::wstring wstr(len, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &wstr[0], len);
    if (!wstr.empty() && wstr.back() == L'\0') wstr.pop_back();
    return wstr;
}

static LRESULT CALLBACK MutatorAlertWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_NCHITTEST:
        return HTTRANSPARENT; // Click-through
    case WM_DESTROY:
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static std::unordered_map<std::string, LayeredIcon> g_iconCache;

MutatorAlertWindow& MutatorAlertWindow::Instance() {
    static MutatorAlertWindow instance;
    return instance;
}

void MutatorAlertWindow::Init(HINSTANCE hInstance, HWND anchor_hwnd) {
    m_hInstance = hInstance;
    m_anchor_hwnd = anchor_hwnd;
    m_last_monitor = nullptr;
    m_last_monitor_rect = {};

    WNDCLASSEXW wc = {
        sizeof(wc),
        CS_CLASSDC,
        MutatorAlertWndProc,
        0L, 0L,
        hInstance,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        L"SC2MutatorAlertNative",
        nullptr
    };
    RegisterClassExW(&wc);

    const std::vector<std::string> types = { "deployment", "propagator", "voidrifts", "killbots", "bombbots" };
    const std::vector<float> default_ratios = { 0.20f, 0.35f, 0.50f, 0.65f, 0.80f };

    m_slots.resize(types.size());
    for (size_t i = 0; i < types.size(); ++i) {
        m_slots[i].type = types[i];
        m_slots[i].x_ratio = default_ratios[i];
        m_slots[i].active = false;
        m_slots[i].hwnd = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW,
            wc.lpszClassName,
            L"SC2 Mutator Toast",
            WS_POPUP,
            0, 0, 1, 1,
            nullptr, nullptr, hInstance, nullptr
        );
        m_type_to_slot[types[i]] = (int)i;

        // Preload icon
        std::string icon_path = "ico/mutator/" + types[i] + ".png";
        auto icon = LoadLayeredIcon(icon_path, 28, 28);
        if (!icon.pixels.empty()) {
            g_iconCache[types[i]] = std::move(icon);
        }
    }
}

void MutatorAlertWindow::SetAnchorWindow(HWND anchor_hwnd) {
    m_anchor_hwnd = anchor_hwnd;
    OnAnchorMoved();
}

void MutatorAlertWindow::OnAnchorMoved() {
    HMONITOR current_monitor = nullptr;
    RECT current_rect = GetTargetMonitorRect(&current_monitor);
    if (current_monitor == m_last_monitor &&
        EqualRect(&current_rect, &m_last_monitor_rect)) {
        return;
    }

    bool any_active = false;
    for (size_t i = 0; i < m_slots.size(); ++i) {
        if (m_slots[i].active && m_slots[i].hwnd) {
            any_active = true;
            RenderSlot(static_cast<int>(i));
        }
    }
    if (!any_active) {
        m_last_monitor = current_monitor;
        m_last_monitor_rect = current_rect;
    }
}

POINT MutatorAlertWindow::ComputePositionForMonitor(const RECT& monitor_rect, int width, int height,
                                                    float x_ratio, float y_ratio) {
    const int mon_w = std::max(1, static_cast<int>(monitor_rect.right - monitor_rect.left));
    const int mon_h = std::max(1, static_cast<int>(monitor_rect.bottom - monitor_rect.top));

    int toast_x = monitor_rect.left + static_cast<int>(static_cast<float>(mon_w) * x_ratio) - width / 2;
    int toast_y = monitor_rect.top + static_cast<int>(static_cast<float>(mon_h) * y_ratio);

    const int min_x = monitor_rect.left + 10;
    const int max_x = std::max(min_x, static_cast<int>(monitor_rect.right) - width - 10);
    const int min_y = monitor_rect.top + 10;
    const int max_y = std::max(min_y, static_cast<int>(monitor_rect.bottom) - height - 10);

    toast_x = std::clamp(toast_x, min_x, max_x);
    toast_y = std::clamp(toast_y, min_y, max_y);
    return { toast_x, toast_y };
}

RECT MutatorAlertWindow::GetTargetMonitorRect(HMONITOR* out_monitor) const {
    HMONITOR monitor = nullptr;
    if (m_anchor_hwnd && IsWindow(m_anchor_hwnd)) {
        monitor = MonitorFromWindow(m_anchor_hwnd, MONITOR_DEFAULTTONEAREST);
    }
    if (monitor) {
        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(monitor, &mi)) {
            if (out_monitor) *out_monitor = monitor;
            return mi.rcMonitor;
        }
    }
    if (out_monitor) *out_monitor = nullptr;
    return { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
}

void MutatorAlertWindow::Shutdown() {
    for (auto& slot : m_slots) {
        if (slot.hwnd) {
            DestroyWindow(slot.hwnd);
            slot.hwnd = nullptr;
        }
    }
    m_slots.clear();
    m_type_to_slot.clear();
    g_iconCache.clear();

    if (m_hInstance) {
        UnregisterClassW(L"SC2MutatorAlertNative", m_hInstance);
        m_hInstance = nullptr;
    }
    m_anchor_hwnd = nullptr;
    m_last_monitor = nullptr;
    m_last_monitor_rect = {};
}

void MutatorAlertWindow::ShowAlert(const std::string& type, const std::string& message, float duration, float x_ratio) {
    auto it = m_type_to_slot.find(type);
    if (it == m_type_to_slot.end()) return;

    int idx = it->second;
    m_slots[idx].message = message;
    m_slots[idx].time_remaining = duration > 0.0f ? duration : 6.0f;
    m_slots[idx].x_ratio = x_ratio;
    m_slots[idx].active = true;

    RenderSlot(idx);
}

void MutatorAlertWindow::HideAlert(const std::string& type) {
    auto it = m_type_to_slot.find(type);
    if (it == m_type_to_slot.end()) return;

    int idx = it->second;
    m_slots[idx].active = false;
    m_slots[idx].time_remaining = 0.0f;
    if (m_slots[idx].hwnd) {
        ShowWindow(m_slots[idx].hwnd, SW_HIDE);
    }
}

void MutatorAlertWindow::HideAll() {
    for (size_t i = 0; i < m_slots.size(); ++i) {
        m_slots[i].active = false;
        m_slots[i].time_remaining = 0.0f;
        if (m_slots[i].hwnd) {
            ShowWindow(m_slots[i].hwnd, SW_HIDE);
        }
    }
}

void MutatorAlertWindow::Update(float delta_time) {
    for (size_t i = 0; i < m_slots.size(); ++i) {
        if (!m_slots[i].active) continue;
        m_slots[i].time_remaining -= delta_time;
        if (m_slots[i].time_remaining <= 0.0f) {
            m_slots[i].active = false;
            if (m_slots[i].hwnd) {
                ShowWindow(m_slots[i].hwnd, SW_HIDE);
            }
        }
    }
}

void MutatorAlertWindow::ShowTestAlerts() {
    ShowAlert("deployment", "30s : 第一波部署", 6.0f, 0.20f);
    ShowAlert("propagator", "30s : 传播者出现", 6.0f, 0.35f);
    ShowAlert("voidrifts",  "30s : 虚空裂隙", 6.0f, 0.50f);
    ShowAlert("killbots",   "30s : 杀戮机器人", 6.0f, 0.65f);
    ShowAlert("bombbots",   "30s : 炸弹机器人", 6.0f, 0.80f);
}

void MutatorAlertWindow::RenderSlot(int slot_idx) {
    if (slot_idx < 0 || slot_idx >= (int)m_slots.size()) return;
    auto& slot = m_slots[slot_idx];
    if (!slot.hwnd) return;

    int width = 250;
    int height = 48;

    HMONITOR target_monitor = nullptr;
    const RECT monitor_rect = GetTargetMonitorRect(&target_monitor);
    m_last_monitor = target_monitor;
    m_last_monitor_rect = monitor_rect;
    const POINT toast_pos = ComputePositionForMonitor(monitor_rect, width, height, slot.x_ratio, 0.70f);
    const int toast_x = toast_pos.x;
    const int toast_y = toast_pos.y;

    HDC hdcScreen = GetDC(NULL);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height; // Top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pBits = nullptr;
    HBITMAP hBitmap = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, &pBits, NULL, 0);
    HGDIOBJ hOldBmp = SelectObject(hdcMem, hBitmap);

    // 1. Fill dark translucent background with mint-green border
    uint32_t* pixels = (uint32_t*)pBits;
    uint8_t bg_alpha = 215;
    uint8_t bg_r = 16, bg_g = 20, bg_b = 28;
    uint32_t premul_bg = (bg_alpha << 24) |
                         ((uint8_t)((bg_r * bg_alpha) / 255) << 16) |
                         ((uint8_t)((bg_g * bg_alpha) / 255) << 8) |
                         ((uint8_t)((bg_b * bg_alpha) / 255));

    uint8_t border_alpha = 240;
    uint8_t b_r = 0, b_g = 255, b_b = 128; // Mint green mutator alert color
    uint32_t premul_border = (border_alpha << 24) |
                             ((uint8_t)((b_r * border_alpha) / 255) << 16) |
                             ((uint8_t)((b_g * border_alpha) / 255) << 8) |
                             ((uint8_t)((b_b * border_alpha) / 255));

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            bool is_border = (x <= 1 || x >= width - 2 || y <= 1 || y >= height - 2);
            pixels[y * width + x] = is_border ? premul_border : premul_bg;
        }
    }

    // 2. Draw icon if cached
    auto icon_it = g_iconCache.find(slot.type);
    if (icon_it != g_iconCache.end()) {
        const auto& icon = icon_it->second;
        icon.BlendOnto(pixels, width, height, 10, (height - icon.height) / 2);
    }

    // 3. Draw text using GDI
    SetBkMode(hdcMem, TRANSPARENT);
    HFONT hFont = CreateFontW(
        20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );
    HGDIOBJ hOldFont = SelectObject(hdcMem, hFont);

    SetTextColor(hdcMem, RGB(0, 255, 128));
    RECT rcText = { 46, 0, width - 10, height };
    std::wstring wmsg = Utf8ToWide(slot.message);
    DrawTextW(hdcMem, wmsg.c_str(), -1, &rcText, DT_SINGLELINE | DT_VCENTER | DT_LEFT);

    // Fix alpha on GDI text pixels
    for (int y = 0; y < height; ++y) {
        for (int x = 46; x < width; ++x) {
            uint32_t val = pixels[y * width + x];
            if ((val & 0xFF000000) == 0 && (val & 0x00FFFFFF) != 0) {
                pixels[y * width + x] = 0xFF000000 | val;
            }
        }
    }

    // 4. Update Layered Window
    POINT ptPos = { toast_x, toast_y };
    SIZE sizeWnd = { width, height };
    POINT ptSrc = { 0, 0 };
    BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };

    SetWindowPos(slot.hwnd, HWND_TOPMOST, toast_x, toast_y, width, height,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    UpdateLayeredWindow(slot.hwnd, hdcScreen, &ptPos, &sizeWnd, hdcMem, &ptSrc, 0, &blend, ULW_ALPHA);
    ShowWindow(slot.hwnd, SW_SHOWNOACTIVATE);

    // Cleanup
    SelectObject(hdcMem, hOldFont);
    DeleteObject(hFont);
    SelectObject(hdcMem, hOldBmp);
    DeleteObject(hBitmap);
    DeleteDC(hdcMem);
    ReleaseDC(NULL, hdcScreen);
}
