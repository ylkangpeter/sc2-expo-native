#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include "config.h"
#include "schedule_manager.h"

class ToastWindow {
public:
    static ToastWindow& Instance();

    void Init(HINSTANCE hInstance, HWND anchor_hwnd = nullptr);
    void SetAnchorWindow(HWND anchor_hwnd);
    void OnAnchorMoved();
    void Shutdown();

    static POINT ComputePositionForMonitor(const RECT& monitor_rect, int width, int height, float position_y);

    void ShowToast(const ScheduleRow& row, const std::string& current_troop, float duration = 8.0f);
    void ShowWaveAlert(const ScheduleRow& row, const std::string& current_troop, float duration);
    void ShowPreview(const ScheduleRow& row, const std::string& current_troop, float duration = 0.0f);
    void ShowTestToast();
    void ShowTestToast(const AppConfig& preview_cfg);
    void Hide();
    void HideGameToast();
    void Update(float delta_time);

    bool IsActive() const { return m_active; }
    bool CanShowWaveAlert(bool previous_wave_started) const {
        return !m_active || (m_kind == Kind::WaveAlert && previous_wave_started);
    }

private:
    enum class Kind { Manual, WaveAlert, Preview };

    ToastWindow() = default;
    ~ToastWindow() { Shutdown(); }

    void RenderToast();
    void ShowToast(const ScheduleRow& row, const std::string& current_troop, float duration, Kind kind);
    RECT GetTargetMonitorRect(HMONITOR* out_monitor = nullptr) const;

    HWND m_hwnd = nullptr;
    HWND m_anchor_hwnd = nullptr;
    HINSTANCE m_hInstance = nullptr;
    HMONITOR m_last_monitor = nullptr;
    RECT m_last_monitor_rect = {};
    bool m_active = false;
    Kind m_kind = Kind::Manual;
    float m_remaining_time = 0.0f;

    std::string m_time_text;
    std::string m_event_text;
    std::string m_tier_text;
    std::vector<std::string> m_unit_icons;
    std::vector<std::pair<std::string, int>> m_hybrid_icons;
    bool m_has_preview_cfg = false;
    AppConfig m_preview_cfg;
};
