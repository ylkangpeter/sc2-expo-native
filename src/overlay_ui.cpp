#include "overlay_ui.h"
#include "imgui.h"
#include "sc2_client.h"
#include "config.h"
#include "troop_manager.h"
#include "texture_loader.h"
#include "commander_manager.h"
#include "hotkeys.h"
#include "artifact_viewer.h"
#include "lock_window.h"
#include "toast_window.h"
#include "mutator_alert_window.h"
#include "settings_window.h"
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <iostream>

#define WIKI_URL "https://starcraft.huijiwiki.com/wiki/%E5%90%88%E4%BD%9C%E4%BB%BB%E5%8A%A1/%E7%AA%81%E5%8F%98%E5%88%97%E8%A1%A8"

OverlayUI& OverlayUI::Instance() {
    static OverlayUI instance;
    return instance;
}

void OverlayUI::Init(ID3D11Device* device, HWND hwnd) {
    m_device = device;
    m_hwnd = hwnd;

    const auto& cfg = AppConfig::Instance();
    m_current_region = cfg.current_region;
    std::transform(m_current_region.begin(), m_current_region.end(), m_current_region.begin(), ::toupper);

    ScheduleManager::Instance().LoadAllMaps(cfg.current_language);
    TroopManager::Instance().LoadAllTroops();
    MutatorManager::Instance().LoadAllMutators();
    CommanderManager::Instance().LoadConfig();
    TextureLoader::Instance().Init(device);

    const auto& map_list = ScheduleManager::Instance().GetMapList();
    if (!map_list.empty()) {
        m_current_map = map_list[0];
    }

    // Hotkey callbacks
    HotkeyManager::Instance().SetCallback(HotkeyAction::LockToggle, [this]() {
        ToggleLock();
    });
    HotkeyManager::Instance().SetCallback(HotkeyAction::MapSwitch, [this]() {
        ToggleMapVariant();
    });
    HotkeyManager::Instance().SetCallback(HotkeyAction::ArtifactToggle, [this]() {
        ToggleArtifact();
    });

    // Default to locked (click-through) on startup as requested
    SetLocked(true);
}

void OverlayUI::UpdateClickThroughState() {
    if (!m_hwnd) return;
    LONG_PTR ex = GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE);
    if (m_locked && !m_show_commander_selector) {
        ex |= WS_EX_TRANSPARENT;
    } else {
        ex &= ~WS_EX_TRANSPARENT;
    }
    SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, ex);
    SetWindowPos(m_hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void OverlayUI::UpdateWindowDimensions() {
    if (!m_hwnd) return;
    const auto& cfg = AppConfig::Instance();

    float font_scale = cfg.font_scale > 0.5f ? cfg.font_scale : 1.0f;
    int base_w = cfg.main_window_width > 120 ? cfg.main_window_width : 180;
    int base_h = cfg.main_window_height > 120 ? cfg.main_window_height : 350;

    int extra_h = (int)std::round(36.0f * font_scale);
    int target_w = base_w;
    int target_h = m_locked ? base_h : (base_h + extra_h);

    if (m_show_commander_selector) {
        float avatar_size = std::clamp(std::round(56.0f * font_scale), 48.0f, 96.0f);
        const auto& avatar_grid = CommanderManager::Instance().GetAvatarGrid();
        size_t max_columns = 0;
        for (const auto& row : avatar_grid) {
            max_columns = std::max(max_columns, row.size());
        }
        int panel_w = (int)std::round((float)max_columns * (avatar_size + 8.0f) + 40.0f);
        target_w = base_w + std::max(685, panel_w);
        target_h = std::max(target_h, (int)std::round(380.0f * font_scale));
    }

    SetWindowPos(m_hwnd, HWND_TOPMOST, 0, 0, target_w, target_h,
                 SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER);
}

bool OverlayUI::IsSettingsOpen() const {
    return SettingsWindow::Instance().IsVisible();
}

void OverlayUI::SetSettingsOpen(bool open) {
    SettingsWindow::Instance().Show(open);
}

void OverlayUI::ToggleSettings() {
    SettingsWindow::Instance().Toggle();
}

void OverlayUI::SetLocked(bool locked) {
    m_locked = locked;
    UpdateClickThroughState();
    LockWindow::Instance().SetLocked(m_locked);

    if (m_locked) {
        if (m_show_commander_selector) {
            m_show_commander_selector = false;
        }
    }
    UpdateWindowDimensions();
}

void OverlayUI::ToggleLock() {
    SetLocked(!m_locked);
}

void OverlayUI::ToggleArtifact() {
    if (!ArtifactViewer::Instance().HasArtifact(m_current_map)) {
        ArtifactViewer::Instance().Hide();
        return;
    }
    ArtifactViewer::Instance().Toggle(m_current_map);
}

void OverlayUI::ToggleMapVariant() {
    std::string switched = ScheduleManager::Instance().SwitchVariant(m_current_map);
    if (switched != m_current_map) {
        m_current_map = switched;
        Sc2Client::Instance().SetManualMap(switched);
        m_last_active_row = -1;
        m_last_toast_seconds = -1;
        m_last_toast_map = m_current_map;
        ToastWindow::Instance().HideGameToast();

        if (ArtifactViewer::Instance().IsVisible()) {
            if (ArtifactViewer::Instance().HasArtifact(m_current_map)) {
                ArtifactViewer::Instance().ShowMap(m_current_map);
            } else {
                ArtifactViewer::Instance().Hide();
            }
        }
    }
}

void OverlayUI::SetCommanderSelectorOpen(bool open) {
    m_show_commander_selector = open;
    if (m_show_commander_selector) {
        if (m_locked) {
            SetLocked(false);
        }
    }
    UpdateClickThroughState();
    UpdateWindowDimensions();
}

void OverlayUI::ToggleCommanderSelector() {
    SetCommanderSelectorOpen(!m_show_commander_selector);
}

void OverlayUI::CheckWaveToastAlert(const Sc2GameState& state) {
    const auto& cfg = AppConfig::Instance();
    if (state.screen_state != "in_game" || state.current_seconds <= 0) return;
    auto& toast = ToastWindow::Instance();
    if (!cfg.toast_allowed || !toast.CanShowWaveAlert(state.current_seconds >= m_last_toast_seconds)) return;

    const auto& schedule = ScheduleManager::Instance().GetSchedule(m_current_map);
    const ScheduleRow* next_alert = nullptr;
    for (const auto& row : schedule) {
        if (row.seconds <= state.current_seconds || row.seconds <= m_last_toast_seconds) continue;
        if (row.seconds - state.current_seconds <= cfg.time_alert_seconds &&
            (!next_alert || row.seconds < next_alert->seconds)) {
            next_alert = &row;
        }
    }
    if (next_alert) {
        toast.ShowWaveAlert(*next_alert, m_current_troop, static_cast<float>(cfg.toast_duration_ms) / 1000.0f);
        m_last_toast_seconds = next_alert->seconds;
    }
}

void OverlayUI::SyncGameState(const Sc2GameState& state, float delta_time) {
    // 1. Synchronize map detection and update ArtifactViewer
    if (!state.current_map.empty()) {
        std::string localized_map = ScheduleManager::Instance().NormalizeToCurrentLanguage(state.current_map);
        if (!localized_map.empty() && localized_map != m_current_map) {
            m_current_map = localized_map;
            m_last_active_row = -1;
            m_last_toast_seconds = -1;
            ToastWindow::Instance().HideGameToast();

            // Refresh or hide artifact viewer for the new map
            if (ArtifactViewer::Instance().IsVisible()) {
                if (ArtifactViewer::Instance().HasArtifact(m_current_map)) {
                    ArtifactViewer::Instance().ShowMap(m_current_map);
                } else {
                    ArtifactViewer::Instance().Hide();
                }
            }
        }
    }

    // Only confirmed session boundaries reset per-game deduplication.
    bool new_game = Sc2Client::Instance().ConsumeNewGameEvent() || state.is_new_game_event;
    bool is_in_game = (state.screen_state == "in_game");
    bool time_rewound = (is_in_game && m_last_game_seconds > 0 && state.current_seconds < m_last_game_seconds);
    bool map_changed = (m_last_toast_map != m_current_map);

    if (new_game || time_rewound || map_changed) {
        m_last_toast_seconds = -1;
        m_last_toast_map = m_current_map;
        m_last_active_row = -1;
        ToastWindow::Instance().HideGameToast();
        MutatorManager::Instance().ResetAlerts();
        MutatorAlertWindow::Instance().HideAll();
    }
    if (is_in_game) {
        m_last_game_seconds = state.current_seconds;
    } else {
        // A missing API response is not a new game. Preserve deduplication and previews.
        ToastWindow::Instance().HideGameToast();
    }

    // The toast window advances its lifetime once per frame, visible or hidden.
    MutatorManager::Instance().Update(state.current_seconds, delta_time, is_in_game && state.current_seconds > 0);
    ToastWindow::Instance().Update(delta_time);
}

void OverlayUI::UpdateBackground(float delta_time) {
    Sc2GameState state = Sc2Client::Instance().GetState();
    auto& cfg = AppConfig::Instance();

    SyncGameState(state, delta_time);

    // Only trigger wave toast when main window is hidden if explicitly enabled in settings
    if (cfg.toast_when_hidden) {
        CheckWaveToastAlert(state);
    }
}

void OverlayUI::Render(float delta_time) {
    Sc2GameState state = Sc2Client::Instance().GetState();

    SyncGameState(state, delta_time);

    // 2. Render Windows
    RenderMainHUD(state);
    if (m_show_commander_selector) {
        RenderCommanderSelector(delta_time);
    }
}

void OverlayUI::RenderMainHUD(const Sc2GameState& state) {
    auto& cfg = AppConfig::Instance();
    ImGuiIO& io = ImGui::GetIO();

    float font_scale = cfg.font_scale > 0.5f ? cfg.font_scale : 1.0f;
    ImGui::GetStyle().FontScaleMain = font_scale;

    int extra_h = (int)std::round(36.0f * font_scale);
    int hud_w = cfg.main_window_width > 120 ? cfg.main_window_width : 180;
    int hud_h = m_locked ? cfg.main_window_height : (cfg.main_window_height + extra_h);

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2((float)hud_w, (float)hud_h));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                            ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar |
                            ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.10f, 0.12f, 0.15f, 0.90f));
    // Subtle clean dark border - no distracting red/green border!
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.24f, 0.28f, 0.35f, 0.6f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(5.0f, 5.0f));

    if (ImGui::Begin("MainHUD", nullptr, flags)) {
        // Drag window by clicking and dragging on the background when unlocked
        if (!m_locked && ImGui::IsWindowHovered() && ImGui::IsMouseDragging(0) && !ImGui::IsAnyItemActive()) {
            ReleaseCapture();
            SendMessageW(m_hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
        }

        // --- Row 1: Game Time Display & Full-Row Drag Handle ---
        std::string time_str = ScheduleManager::FormatSecondsToTime(state.current_seconds);
        ImVec2 time_start_pos = ImGui::GetCursorScreenPos();
        float avail_w = ImGui::GetContentRegionAvail().x;
        float row_h = ImGui::GetTextLineHeightWithSpacing() * 1.15f;

        // Cover the entire row width with an invisible button to capture dragging anywhere on this line
        ImGui::InvisibleButton("##TimeRowDragHandle", ImVec2(avail_w, row_h));
        bool row_hovered = ImGui::IsItemHovered();
        bool row_dragging = ImGui::IsItemActive() && ImGui::IsMouseDragging(0);

        // Draw the time text over the invisible button
        ImGui::SetCursorScreenPos(ImVec2(time_start_pos.x + 2.0f, time_start_pos.y));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 1.0f, 0.5f, 1.0f));
        ImGui::Text(" Time: %s", time_str.c_str());
        ImGui::PopStyleColor();

        if (!m_locked && (row_hovered || ImGui::IsItemHovered())) {
            ImGui::SetTooltip("按住可拖动窗口位置");
            if (row_dragging || ImGui::IsMouseDragging(0)) {
                ReleaseCapture();
                SendMessageW(m_hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            }
        }

        // --- Row 2: Map selection & Variant buttons ---
        const auto& maps = ScheduleManager::Instance().GetMapList();
        MapVariant var;
        bool has_variant = ScheduleManager::Instance().GetVariant(m_current_map, var);

        float spacing = ImGui::GetStyle().ItemSpacing.x;
        if (has_variant) {
            float opt1_w = ImGui::CalcTextSize(var.opt1.c_str()).x;
            float opt2_w = ImGui::CalcTextSize(var.opt2.c_str()).x;
            float btn_w = std::max(opt1_w, opt2_w) + ImGui::GetStyle().FramePadding.x * 2.0f + 6.0f;
            float btn_h = ImGui::GetFrameHeight();
            float min_combo_w = ImGui::CalcTextSize("地图..").x + btn_h;
            bool can_fit = (avail_w >= (btn_w * 2.0f + spacing * 2.0f + min_combo_w));

            float combo_w = can_fit ? (avail_w - (2.0f * btn_w + spacing) - spacing) : avail_w;
            ImGui::SetNextItemWidth(combo_w);
            if (ImGui::BeginCombo("##MapCombo", m_current_map.c_str())) {
                for (const auto& m : maps) {
                    bool is_selected = (m == m_current_map);
                    if (ImGui::Selectable(m.c_str(), is_selected)) {
                        m_current_map = m;
                        Sc2Client::Instance().SetManualMap(m);
                        m_last_active_row = -1;
                        m_last_toast_seconds = -1;
                        m_last_toast_map = m_current_map;
                        ToastWindow::Instance().HideGameToast();
                        if (ArtifactViewer::Instance().IsVisible()) {
                            if (ArtifactViewer::Instance().HasArtifact(m_current_map)) {
                                ArtifactViewer::Instance().ShowMap(m_current_map);
                            } else {
                                ArtifactViewer::Instance().Hide();
                            }
                        }
                    }
                    if (is_selected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }

            if (can_fit) {
                ImGui::SameLine();
            } else {
                // When space is extremely tight, place buttons on the next row aligned right
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail_w - (btn_w * 2.0f + spacing));
            }

            bool is_opt1 = (var.current_suffix == var.opt1);
            if (is_opt1) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.6f, 0.9f, 0.9f));
            if (ImGui::Button(var.opt1.c_str(), ImVec2(btn_w, btn_h))) {
                m_current_map = var.prefix + "-" + var.opt1;
                Sc2Client::Instance().SetManualMap(m_current_map);
                m_last_active_row = -1;
                m_last_toast_seconds = -1;
                m_last_toast_map = m_current_map;
                ToastWindow::Instance().HideGameToast();
                if (ArtifactViewer::Instance().IsVisible()) {
                    if (ArtifactViewer::Instance().HasArtifact(m_current_map)) {
                        ArtifactViewer::Instance().ShowMap(m_current_map);
                    } else {
                        ArtifactViewer::Instance().Hide();
                    }
                }
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("切换到变种 %s (快捷键: Ctrl+Shift+[ 或 Ctrl+[)", var.opt1.c_str());
            }
            if (is_opt1) ImGui::PopStyleColor();

            ImGui::SameLine();
            bool is_opt2 = (var.current_suffix == var.opt2);
            if (is_opt2) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.6f, 0.9f, 0.9f));
            if (ImGui::Button(var.opt2.c_str(), ImVec2(btn_w, btn_h))) {
                m_current_map = var.prefix + "-" + var.opt2;
                Sc2Client::Instance().SetManualMap(m_current_map);
                m_last_active_row = -1;
                m_last_toast_seconds = -1;
                m_last_toast_map = m_current_map;
                ToastWindow::Instance().HideGameToast();
                if (ArtifactViewer::Instance().IsVisible()) {
                    if (ArtifactViewer::Instance().HasArtifact(m_current_map)) {
                        ArtifactViewer::Instance().ShowMap(m_current_map);
                    } else {
                        ArtifactViewer::Instance().Hide();
                    }
                }
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("切换到变种 %s (快捷键: Ctrl+Shift+[ 或 Ctrl+[)", var.opt2.c_str());
            }
            if (is_opt2) ImGui::PopStyleColor();
        } else {
            ImGui::SetNextItemWidth(avail_w);
            if (ImGui::BeginCombo("##MapCombo", m_current_map.c_str())) {
                for (const auto& m : maps) {
                    bool is_selected = (m == m_current_map);
                    if (ImGui::Selectable(m.c_str(), is_selected)) {
                        m_current_map = m;
                        Sc2Client::Instance().SetManualMap(m);
                        m_last_active_row = -1;
                        m_last_toast_seconds = -1;
                        m_last_toast_map = m_current_map;
                        ToastWindow::Instance().HideGameToast();
                        if (ArtifactViewer::Instance().IsVisible()) {
                            if (ArtifactViewer::Instance().HasArtifact(m_current_map)) {
                                ArtifactViewer::Instance().ShowMap(m_current_map);
                            } else {
                                ArtifactViewer::Instance().Hide();
                            }
                        }
                    }
                    if (is_selected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
        }

        // --- Row 3: Wave Schedule Table ---
        const auto& schedule = ScheduleManager::Instance().GetSchedule(m_current_map);

        // Find upcoming event
        int active_row = -1;
        int active_seconds = -1;
        for (int i = 0; i < (int)schedule.size(); ++i) {
            if (schedule[i].seconds >= state.current_seconds) {
                active_row = i;
                active_seconds = schedule[i].seconds;
                break;
            }
        }
        if (active_row == -1 && !schedule.empty()) {
            active_row = (int)schedule.size() - 1;
            active_seconds = schedule.back().seconds;
        }

        // Auto trigger toast within threshold (ONLY during active in-game match)
        CheckWaveToastAlert(state);

        // --- Row 4: Schedule Table (relative 100% width, dynamic columns based on font) ---
        float table_h = (float)cfg.table_height;
        if (ImGui::BeginTable("ScheduleTable", 3, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg, ImVec2(avail_w, table_h))) {
            float time_col_w = ImGui::CalcTextSize("00:00").x + ImGui::GetStyle().CellPadding.x * 2.0f + 6.0f;
            float tier_col_w = ImGui::CalcTextSize("阶数").x + ImGui::GetStyle().CellPadding.x * 2.0f + 6.0f;
            ImGui::TableSetupColumn("时间", ImGuiTableColumnFlags_WidthFixed, time_col_w);
            ImGui::TableSetupColumn("波次/事件", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("阶数", ImGuiTableColumnFlags_WidthFixed, tier_col_w);
            ImGui::TableHeadersRow();

            for (int i = 0; i < (int)schedule.size(); ++i) {
                const auto& row = schedule[i];
                ImGui::TableNextRow();

                ImVec4 text_color(1.0f, 1.0f, 1.0f, 0.85f);
                if (i < active_row) {
                    text_color = ImVec4(0.5f, 0.5f, 0.5f, 0.6f);
                } else if (i == active_row) {
                    text_color = ImVec4(0.0f, 1.0f, 0.5f, 1.0f);
                    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImColor(0, 255, 128, 45));
                } else if (row.seconds > state.current_seconds && (row.seconds - state.current_seconds) <= cfg.time_alert_seconds) {
                    text_color = ImVec4(0.0f, 0.85f, 1.0f, 1.0f);
                    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImColor(0, 191, 255, 35));
                }

                ImGui::TableSetColumnIndex(0);
                ImGui::PushStyleColor(ImGuiCol_Text, text_color);
                if (m_locked) {
                    ImGui::TextUnformatted(row.time_text.c_str());
                } else {
                    ImGui::PushID(i);
                    const std::string label = row.time_text + "###ScheduleRow";
                    constexpr ImGuiSelectableFlags row_flags = ImGuiSelectableFlags_SpanAllColumns |
                                                               ImGuiSelectableFlags_AllowDoubleClick;
                    if (ImGui::Selectable(label.c_str(), false, row_flags) &&
                        ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                        ToastWindow::Instance().ShowPreview(row, m_current_troop);
                    }
                    ImGui::PopID();
                }

                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(row.event_text.c_str());

                ImGui::TableSetColumnIndex(2);
                ImGui::TextUnformatted(row.tier.c_str());

                ImGui::PopStyleColor();

                if (i == active_row && m_last_active_row != active_row) {
                    ImGui::SetScrollHereY(0.4f);
                    m_last_active_row = active_row;
                }
            }
            ImGui::EndTable();
        }

        // --- Row 5: Mutator Icons (Distributed proportionally across avail_w) ---
        ImGui::Spacing();
        const auto& mutator_types = MutatorManager::Instance().GetTypes();
        int m_count = (int)mutator_types.size();
        if (m_count > 0) {
            float frame_pad = ImGui::GetStyle().FramePadding.x * 2.0f;
            float icon_cell_w = (avail_w - (m_count - 1) * spacing) / (float)m_count - frame_pad;
            float icon_size = std::clamp(icon_cell_w, 16.0f, 30.0f * font_scale);
            for (int mi = 0; mi < m_count; ++mi) {
                const auto& mt = mutator_types[mi];
                bool enabled = MutatorManager::Instance().IsMutatorEnabled(mt);
                std::string icon_path = "ico/mutator/" + mt + ".png";
                TextureData td = TextureLoader::Instance().LoadTexture(icon_path);

                ImVec4 tint = enabled ? ImVec4(1, 1, 1, 1) : ImVec4(0.35f, 0.35f, 0.35f, 0.4f);
                if (td.srv) {
                    if (ImGui::ImageButton(mt.c_str(), (ImTextureID)td.srv, ImVec2(icon_size, icon_size), ImVec2(0, 0), ImVec2(1, 1), ImVec4(0, 0, 0, 0), tint)) {
                        if (!m_locked) {
                            MutatorManager::Instance().ToggleMutator(mt);
                        }
                    }
                } else {
                    if (ImGui::Button(mt.substr(0, 3).c_str(), ImVec2(icon_size, icon_size))) {
                        if (!m_locked) MutatorManager::Instance().ToggleMutator(mt);
                    }
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("%s (点击%s)", mt.c_str(), enabled ? "关闭" : "开启");
                }
                if (mi < m_count - 1) {
                    ImGui::SameLine();
                }
            }
        }

        // --- Row 6: Action Buttons (Expand Commander / Artifact) ---
        if (!m_locked) {
            ImGui::Spacing();
            float btn_w = (avail_w - spacing) * 0.5f;
            float btn_h = ImGui::GetFrameHeight();

            if (ImGui::Button(m_show_commander_selector ? "收起" : "替换指挥官", ImVec2(btn_w, btn_h))) {
                ToggleCommanderSelector();
            }
            ImGui::SameLine();
            bool has_art = ArtifactViewer::Instance().HasArtifact(m_current_map);
            if (!has_art) {
                ImGui::BeginDisabled(true);
            }
            if (ImGui::Button("神器点位", ImVec2(avail_w - btn_w - spacing, btn_h))) {
                if (has_art) {
                    ToggleArtifact();
                }
            }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                if (has_art) {
                    std::string target = ArtifactViewer::Instance().ResolveArtifactMap(m_current_map);
                    ImGui::SetTooltip("查看当前地图 [%s] 泽拉图神器点位 (Ctrl+Shift+\\ / Ctrl+\\)", target.c_str());
                } else {
                    ImGui::SetTooltip("当前地图无专属神器");
                }
            }
            if (!has_art) {
                ImGui::EndDisabled();
            }
        }
    }
    ImGui::End();

    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

void OverlayUI::RenderCommanderSelector(float delta_time) {
    ImGuiIO& io = ImGui::GetIO();
    auto& cfg = AppConfig::Instance();

    // Side panel to the right of HUD: dynamic offset based on main HUD width
    float hud_w = (float)(cfg.main_window_width > 120 ? cfg.main_window_width : 180);
    float side_panel_x = hud_w + 10.0f;
    ImGui::SetNextWindowPos(ImVec2(side_panel_x, 0));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x - side_panel_x, io.DisplaySize.y));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                            ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar |
                            ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.12f, 0.14f, 0.18f, 0.95f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.6f, 0.9f, 0.8f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));

    if (ImGui::Begin("CommanderSelectorPanel", nullptr, flags)) {
        float font_scale = cfg.font_scale > 0.5f ? cfg.font_scale : 1.0f;

        // Header
        ImGui::TextColored(ImVec4(0.0f, 0.8f, 1.0f, 1.0f), "指挥官替换器 (Commander Selector)");
        float close_w = ImGui::CalcTextSize("收起 X").x + ImGui::GetStyle().FramePadding.x * 2.0f + 8.0f;
        float close_h = ImGui::GetFrameHeight();
        ImGui::SameLine(ImGui::GetWindowWidth() - close_w - ImGui::GetStyle().WindowPadding.x);
        if (ImGui::Button("收起 X", ImVec2(close_w, close_h))) {
            ToggleCommanderSelector();
        }

        ImGui::Separator();
        ImGui::Spacing();

        // Region selection
        ImGui::Text("选择服务器区域: ");
        ImGui::SameLine();
        std::vector<std::string> regions = { "CN", "KR", "EU", "US" };
        float reg_h = ImGui::GetFrameHeight();
        for (const auto& reg : regions) {
            float reg_w = ImGui::CalcTextSize(reg.c_str()).x + ImGui::GetStyle().FramePadding.x * 2.0f + 10.0f;
            bool is_curr = (m_current_region == reg);
            if (is_curr) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.6f, 0.9f, 0.9f));
            if (ImGui::Button(reg.c_str(), ImVec2(reg_w, reg_h))) {
                m_current_region = reg;
                AppConfig::Instance().current_region = reg;
                AppConfig::Instance().Save();
            }
            if (is_curr) ImGui::PopStyleColor();
            ImGui::SameLine();
        }
        ImGui::NewLine();
        ImGui::Spacing();

        // Commander avatars grid (2 rows of commanders, dynamically scaled)
        float avatar_size = std::clamp(std::round(56.0f * font_scale), 48.0f, 96.0f);
        const auto& grid = CommanderManager::Instance().GetAvatarGrid();
        for (const auto& row : grid) {
            for (const auto& cmd : row) {
                std::string icon_path = "ico/commander/" + cmd + ".png";
                TextureData td = TextureLoader::Instance().LoadTexture(icon_path);

                if (td.srv) {
                    if (ImGui::ImageButton(cmd.c_str(), (ImTextureID)td.srv, ImVec2(avatar_size, avatar_size))) {
                        if (CommanderManager::Instance().CopyReplacementLink(cmd, m_current_region)) {
                            m_notice_text = "已复制指令: 替换为 " + cmd + " 指挥官";
                            m_notice_expire = 3.5f;
                        }
                    }
                } else {
                    if (ImGui::Button(cmd.c_str(), ImVec2(avatar_size, avatar_size))) {
                        if (CommanderManager::Instance().CopyReplacementLink(cmd, m_current_region)) {
                            m_notice_text = "已复制指令: 替换为 " + cmd + " 指挥官";
                            m_notice_expire = 3.5f;
                        }
                    }
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("点击复制 %s 替换指令", cmd.c_str());
                }
                ImGui::SameLine();
            }
            ImGui::NewLine();
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // Random & Wiki buttons (scaled dynamically based on text metrics)
        float btn1_w = ImGui::CalcTextSize("随机指挥官 (Random)").x + ImGui::GetStyle().FramePadding.x * 2.0f + 12.0f;
        float btn2_w = ImGui::CalcTextSize("突变列表 Wiki").x + ImGui::GetStyle().FramePadding.x * 2.0f + 12.0f;
        float b_h = ImGui::GetFrameHeight() * 1.15f;

        if (ImGui::Button("随机指挥官 (Random)", ImVec2(btn1_w, b_h))) {
            std::string picked = CommanderManager::Instance().PickRandomCommander(m_current_region, AppConfig::Instance().blacklist);
            if (!picked.empty()) {
                CommanderManager::Instance().CopyReplacementLink(picked, m_current_region);
                m_notice_text = "已随机挑选并复制: 替换为 " + picked + " 指挥官";
                m_notice_expire = 3.5f;
            }
        }

        ImGui::SameLine();
        if (ImGui::Button("突变列表 Wiki", ImVec2(btn2_w, b_h))) {
            ShellExecuteA(NULL, "open", WIKI_URL, NULL, NULL, SW_SHOWNORMAL);
        }

        // Ephemeral notification
        if (m_notice_expire > 0.0f) {
            m_notice_expire -= delta_time;
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.5f, 1.0f), "  [OK] %s", m_notice_text.c_str());
        }

        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.75f, 0.75f, 0.75f, 0.85f),
            "使用说明：点击头像复制指令后，在游戏聊天框按 Ctrl+V 发送，并双击发送出的链接即可进入替换图。");
    }
    ImGui::End();

    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}
