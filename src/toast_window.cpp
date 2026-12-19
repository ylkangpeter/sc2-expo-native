#include "toast_window.h"
#include "toast_sound.h"
#include "config.h"
#include "texture_loader.h"
#include "troop_manager.h"
#include <algorithm>
#include <cmath>
#include <utility>

static std::wstring Utf8ToWide(const std::string& str) {
    if (str.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, nullptr, 0);
    if (len <= 0) return L"";
    std::wstring wstr(len, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &wstr[0], len);
    if (!wstr.empty() && wstr.back() == L'\0') wstr.pop_back();
    return wstr;
}

static LRESULT CALLBACK ToastWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_NCHITTEST:
        return HTTRANSPARENT; // Always click-through!
    case WM_DESTROY:
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

ToastWindow& ToastWindow::Instance() {
    static ToastWindow instance;
    return instance;
}

void ToastWindow::Init(HINSTANCE hInstance, HWND anchor_hwnd) {
    m_hInstance = hInstance;
    m_anchor_hwnd = anchor_hwnd;
    m_last_monitor = nullptr;
    m_last_monitor_rect = {};

    WNDCLASSEXW wc = {
        sizeof(wc),
        CS_CLASSDC,
        ToastWndProc,
        0L, 0L,
        hInstance,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        L"SC2ToastOverlayNative",
        nullptr
    };
    RegisterClassExW(&wc);

    // Create layered, click-through, tool window
    m_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW,
        wc.lpszClassName,
        L"SC2 Toast Overlay",
        WS_POPUP,
        0, 0, 1, 1,
        nullptr, nullptr, hInstance, nullptr
    );
}

void ToastWindow::SetAnchorWindow(HWND anchor_hwnd) {
    m_anchor_hwnd = anchor_hwnd;
    OnAnchorMoved();
}

void ToastWindow::OnAnchorMoved() {
    if (!m_active || !m_hwnd) return;
    HMONITOR current_monitor = nullptr;
    RECT current_rect = GetTargetMonitorRect(&current_monitor);
    if (current_monitor == m_last_monitor &&
        EqualRect(&current_rect, &m_last_monitor_rect)) {
        return;
    }
    RenderToast();
}

POINT ToastWindow::ComputePositionForMonitor(const RECT& monitor_rect, int width, int height, float position_y) {
    const int mon_w = std::max(1, static_cast<int>(monitor_rect.right - monitor_rect.left));
    const int mon_h = std::max(1, static_cast<int>(monitor_rect.bottom - monitor_rect.top));

    int toast_x = monitor_rect.left + (mon_w - width) / 2;
    int toast_y = monitor_rect.top + static_cast<int>(static_cast<float>(mon_h) * position_y);

    const int min_x = monitor_rect.left + 10;
    const int max_x = std::max(min_x, static_cast<int>(monitor_rect.right) - width - 10);
    const int min_y = monitor_rect.top + 10;
    const int max_y = std::max(min_y, static_cast<int>(monitor_rect.bottom) - height - 10);

    toast_x = std::clamp(toast_x, min_x, max_x);
    toast_y = std::clamp(toast_y, min_y, max_y);
    return { toast_x, toast_y };
}

RECT ToastWindow::GetTargetMonitorRect(HMONITOR* out_monitor) const {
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

void ToastWindow::Shutdown() {
    if (m_hwnd) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    if (m_hInstance) {
        UnregisterClassW(L"SC2ToastOverlayNative", m_hInstance);
        m_hInstance = nullptr;
    }
    m_anchor_hwnd = nullptr;
    m_last_monitor = nullptr;
    m_last_monitor_rect = {};
}

void ToastWindow::ShowToast(const ScheduleRow& row, const std::string& current_troop, float duration) {
    ShowToast(row, current_troop, duration, Kind::Manual);
}

void ToastWindow::ShowWaveAlert(const ScheduleRow& row, const std::string& current_troop, float duration) {
    ShowToast(row, current_troop, duration, Kind::WaveAlert);
}

void ToastWindow::ShowPreview(const ScheduleRow& row, const std::string& current_troop, float duration) {
    ShowToast(row, current_troop, duration, Kind::Preview);
}

void ToastWindow::ShowToast(const ScheduleRow& row, const std::string& current_troop, float duration, Kind kind) {
    const auto& cfg = (kind == Kind::Preview && m_has_preview_cfg) ? m_preview_cfg : AppConfig::Instance();
    if (!cfg.toast_allowed && kind != Kind::Preview) return;
    if (kind != Kind::Preview) {
        m_has_preview_cfg = false;
    }

    m_time_text = row.time_text;
    m_event_text = row.event_text;
    m_tier_text = row.tier;
    m_hybrid_icons = row.hybrids;
    m_unit_icons.clear();

    if (!row.tier.empty() && row.tier[0] == 'T') {
        try {
            int t_num = std::stoi(row.tier.substr(1));
            m_unit_icons = TroopManager::Instance().GetUnitsForTier(current_troop, t_num);
        } catch (...) {}
    }

    m_remaining_time = duration > 0.0f ? duration : (float)cfg.toast_duration_ms / 1000.0f;
    m_kind = kind;
    m_active = true;
    RenderToast();
    if (m_hwnd && cfg.toast_sound_enabled) ToastSound::Play(cfg.toast_sound_id);
}

void ToastWindow::ShowTestToast() {
    m_has_preview_cfg = false;
    ScheduleRow test_row;
    test_row.time_text = "18:00";
    test_row.event_text = "红点-左上 (Toast 预览)";
    test_row.tier = "T5";
    test_row.hybrids = {{"hybridnemesis", 1}, {"hybriddestroyer", 3}, {"hybridbehemoth", 1}};
    ShowPreview(test_row, "", 6.0f);
}

void ToastWindow::ShowTestToast(const AppConfig& preview_cfg) {
    m_preview_cfg = preview_cfg;
    m_has_preview_cfg = true;
    ScheduleRow test_row;
    test_row.time_text = "18:00";
    test_row.event_text = "红点-左上 (Toast 预览)";
    test_row.tier = "T5";
    test_row.hybrids = {{"hybridnemesis", 1}, {"hybriddestroyer", 3}, {"hybridbehemoth", 1}};
    ShowPreview(test_row, "", 6.0f);
}

void ToastWindow::Hide() {
    m_active = false;
    m_kind = Kind::Manual;
    m_remaining_time = 0.0f;
    m_has_preview_cfg = false;
    if (m_hwnd) {
        ShowWindow(m_hwnd, SW_HIDE);
    }
}

void ToastWindow::HideGameToast() {
    if (m_kind != Kind::Preview) Hide();
}

void ToastWindow::Update(float delta_time) {
    if (!m_active) return;
    m_remaining_time -= delta_time;
    if (m_remaining_time <= 0.0f) {
        Hide();
    }
}

void ToastWindow::RenderToast() {
    if (!m_hwnd) return;
    const auto& cfg = (m_kind == Kind::Preview && m_has_preview_cfg) ? m_preview_cfg : AppConfig::Instance();

    float scale = (cfg.toast_scale > 0.3f && cfg.toast_scale < 3.0f) ? cfg.toast_scale : 1.0f;
    HMONITOR target_monitor = nullptr;
    const RECT monitor_rect = GetTargetMonitorRect(&target_monitor);
    m_last_monitor = target_monitor;
    m_last_monitor_rect = monitor_rect;
    const int screen_w = std::max(1, static_cast<int>(monitor_rect.right - monitor_rect.left));
    const int max_width = std::max(1, screen_w - 20);
    const int padding = std::min(static_cast<int>(15 * scale), max_width / 4);
    const int icon_size = static_cast<int>(28 * scale);
    const int count_gap = static_cast<int>(3 * scale);
    const int icon_gap = static_cast<int>(8 * scale);
    const int text_height = static_cast<int>(56 * scale);

    HDC hdcScreen = GetDC(nullptr);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);
    if (!hdcMem) {
        ReleaseDC(nullptr, hdcScreen);
        return;
    }
    HFONT hFont = CreateFontW(
        static_cast<int>(24 * scale), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );
    HGDIOBJ hOldFont = SelectObject(hdcMem, hFont);
    constexpr UINT text_flags = DT_SINGLELINE | DT_NOPREFIX;

    std::string text = "[ " + m_time_text + " ]  " + m_event_text;
    if (!m_tier_text.empty()) text += "  [" + m_tier_text + "]";
    const std::wstring wide_text = Utf8ToWide(text);
    RECT text_measure{};
    DrawTextW(hdcMem, wide_text.c_str(), -1, &text_measure, text_flags | DT_CALCRECT);

    struct HybridLabel {
        LayeredIcon icon;
        std::wstring count;
        int width;
    };
    std::vector<HybridLabel> hybrids;
    int hybrids_width = 0;
    for (const auto& [name, count] : m_hybrid_icons) {
        auto icon = LoadLayeredIcon("ico/troops/hybrid/" + name + ".webp", icon_size, icon_size);
        if (icon.pixels.empty()) continue;

        std::wstring label = L"×" + std::to_wstring(count);
        RECT count_measure{};
        DrawTextW(hdcMem, label.c_str(), -1, &count_measure, text_flags | DT_CALCRECT);
        const int label_width = icon_size + count_gap + count_measure.right;
        if (!hybrids.empty()) hybrids_width += icon_gap;
        hybrids_width += label_width;
        hybrids.push_back({std::move(icon), std::move(label), label_width});
    }

    const int text_gap = hybrids.empty() ? 0 : padding;
    const int content_width = text_measure.right + text_gap + hybrids_width;
    const bool wrap_icons = !hybrids.empty() && content_width + 2 * padding > max_width;
    const int width = std::min(max_width, std::max(static_cast<int>(460 * scale), content_width + 2 * padding));
    const int height = text_height + (wrap_icons ? icon_size + icon_gap : 0);
    const POINT toast_pos = ComputePositionForMonitor(monitor_rect, width, height, cfg.toast_position_y);
    const int toast_x = toast_pos.x;
    const int toast_y = toast_pos.y;

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height; // Top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pBits = nullptr;
    HBITMAP hBitmap = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, &pBits, NULL, 0);
    if (!hBitmap) {
        SelectObject(hdcMem, hOldFont);
        DeleteObject(hFont);
        DeleteDC(hdcMem);
        ReleaseDC(nullptr, hdcScreen);
        return;
    }
    HGDIOBJ hOldBmp = SelectObject(hdcMem, hBitmap);

    // 1. Fill smooth rounded dark background with alpha into pBits
    uint32_t* pixels = (uint32_t*)pBits;
    uint8_t alpha = 210; // ~82% opacity
    uint8_t r = 16, g = 20, b = 28; // Deep navy slate
    uint32_t premul_bg = (alpha << 24) |
                         ((uint8_t)((r * alpha) / 255) << 16) |
                         ((uint8_t)((g * alpha) / 255) << 8) |
                         ((uint8_t)((b * alpha) / 255));

    uint8_t border_alpha = 240;
    float border_r = (cfg.toast_border_color.size() >= 3) ? cfg.toast_border_color[0] : 0.0f;
    float border_g = (cfg.toast_border_color.size() >= 3) ? cfg.toast_border_color[1] : 0.75f;
    float border_b = (cfg.toast_border_color.size() >= 3) ? cfg.toast_border_color[2] : 1.0f;
    uint8_t br = (uint8_t)std::clamp((int)(border_r * 255.0f), 0, 255);
    uint8_t bg_c = (uint8_t)std::clamp((int)(border_g * 255.0f), 0, 255);
    uint8_t bb = (uint8_t)std::clamp((int)(border_b * 255.0f), 0, 255);
    uint32_t premul_border = (border_alpha << 24) |
                            ((uint8_t)((br * border_alpha) / 255) << 16) |
                            ((uint8_t)((bg_c * border_alpha) / 255) << 8) |
                            ((uint8_t)((bb * border_alpha) / 255));

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            bool is_border = cfg.toast_show_border &&
                             (x <= 1 || x >= width - 2 || y <= 1 || y >= height - 2);
            pixels[y * width + x] = is_border ? premul_border : premul_bg;
        }
    }

    const int inline_x = (width - content_width) / 2 + text_measure.right + text_gap;
    const int icon_x = wrap_icons ? std::max(padding, (width - hybrids_width) / 2) : inline_x;
    const int icon_y = wrap_icons ? text_height : (text_height - icon_size) / 2;
    int x = icon_x;
    for (const auto& hybrid : hybrids) {
        if (x + hybrid.width > width - padding) break;
        hybrid.icon.BlendOnto(pixels, width, height, x, icon_y);
        x += hybrid.width + icon_gap;
    }

    // Draw the event text and counts with the configured text color.
    SetBkMode(hdcMem, TRANSPARENT);
    float text_r = (cfg.toast_text_color.size() >= 3) ? cfg.toast_text_color[0] : 0.0f;
    float text_g = (cfg.toast_text_color.size() >= 3) ? cfg.toast_text_color[1] : 0.86f;
    float text_b = (cfg.toast_text_color.size() >= 3) ? cfg.toast_text_color[2] : 1.0f;
    uint8_t tr = (uint8_t)std::clamp((int)(text_r * 255.0f), 0, 255);
    uint8_t tg = (uint8_t)std::clamp((int)(text_g * 255.0f), 0, 255);
    uint8_t tb = (uint8_t)std::clamp((int)(text_b * 255.0f), 0, 255);
    SetTextColor(hdcMem, RGB(tr, tg, tb));
    const int text_right = (wrap_icons || hybrids.empty()) ? width - padding : icon_x - text_gap;
    const int text_left = (wrap_icons || hybrids.empty()) ? padding : text_right - text_measure.right;
    RECT rcText = { text_left, 0, text_right, text_height };
    DrawTextW(hdcMem, wide_text.c_str(), -1, &rcText, text_flags | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);

    x = icon_x;
    for (const auto& hybrid : hybrids) {
        if (x + hybrid.width > width - padding) break;
        RECT count_rect = { x + icon_size + count_gap, icon_y, x + hybrid.width, icon_y + icon_size };
        DrawTextW(hdcMem, hybrid.count.c_str(), -1, &count_rect, text_flags | DT_VCENTER | DT_LEFT);
        x += hybrid.width + icon_gap;
    }
    GdiFlush();

    // Ensure drawn GDI text has proper non-zero alpha in the 32-bit DIB
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint32_t val = pixels[y * width + x];
            if ((val & 0xFF000000) == 0 && (val & 0x00FFFFFF) != 0) {
                pixels[y * width + x] = 0xFF000000 | val;
            }
        }
    }

    // 3. Update layered window
    POINT ptPos = { toast_x, toast_y };
    SIZE sizeWnd = { width, height };
    POINT ptSrc = { 0, 0 };
    float opacity = std::clamp(cfg.toast_opacity, 0.1f, 1.0f);
    BYTE source_alpha = (BYTE)std::lround(opacity * 255.0f);
    BLENDFUNCTION blend = { AC_SRC_OVER, 0, source_alpha, AC_SRC_ALPHA };

    SetWindowPos(m_hwnd, HWND_TOPMOST, toast_x, toast_y, width, height,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);

    UpdateLayeredWindow(m_hwnd, hdcScreen, &ptPos, &sizeWnd, hdcMem, &ptSrc, 0, &blend, ULW_ALPHA);
    ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);

    // Cleanup
    SelectObject(hdcMem, hOldFont);
    DeleteObject(hFont);
    SelectObject(hdcMem, hOldBmp);
    DeleteObject(hBitmap);
    DeleteDC(hdcMem);
    ReleaseDC(NULL, hdcScreen);
}
