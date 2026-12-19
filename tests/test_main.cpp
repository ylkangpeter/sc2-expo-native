#include <windows.h>
#include <wincodec.h>
#include <iostream>
#include <cassert>
#include <string>
#include <vector>
#include <fstream>
#include <filesystem>

#include "config.h"
#include "map_detector.h"
#include "schedule_manager.h"
#include "troop_manager.h"
#include "mutator_manager.h"
#include "commander_manager.h"
#include "texture_loader.h"
#include "artifact_viewer.h"
#include "sc2_client.h"
#include "hotkeys.h"
#include "toast_sound.h"
#include "toast_window.h"
#include "mutator_alert_window.h"
#include "settings_window.h"

#include "test_assert.h"

void TestOverlayLifecycle();

void TestConfig() {
    std::cout << "Running TestConfig..." << std::endl;
    AppConfig& cfg = AppConfig::Instance();
    TEST_ASSERT(!cfg.current_region.empty(), "Region should not be empty");
    TEST_ASSERT(!cfg.current_language.empty(), "Language should not be empty");
    TEST_ASSERT(cfg.time_alert_seconds == 30, "Time alert seconds should default to 30");
    TEST_ASSERT(cfg.artifact_positions.size() == 6, "There should be 6 artifact map positions configured");
    TEST_ASSERT(cfg.main_window_width == 180, "main_window_width should default to 180");
    TEST_ASSERT(cfg.main_window_height == 350, "main_window_height should default to 350");
    TEST_ASSERT(cfg.table_height == 235, "table_height should default to 235");
    TEST_ASSERT(cfg.config_version == 2, "config_version should default to 2");
    TEST_ASSERT(cfg.NeedsMigration() == false, "Default config should not need migration");
    TEST_ASSERT(std::abs(cfg.toast_position_y - 0.18f) < 0.01f, "toast_position_y should default to 0.18");
    TEST_ASSERT(std::abs(cfg.toast_scale - 1.43f) < 0.01f, "toast_scale should default to 1.43");
    TEST_ASSERT(cfg.toast_text_color.size() == 3, "toast_text_color should have 3 components");
    TEST_ASSERT(cfg.toast_border_color.size() == 3, "toast_border_color should have 3 components");
    TEST_ASSERT(cfg.toast_when_hidden == false, "toast_when_hidden should default to false");
    TEST_ASSERT(!cfg.toast_sound_enabled, "Toast sound should default to off");
    TEST_ASSERT(cfg.toast_show_border == true, "toast_show_border should default to true");
    TEST_ASSERT(std::abs(cfg.toast_opacity - 1.0f) < 0.01f, "toast_opacity should default to 1.0");

    // Test save & reload
    cfg.toast_when_hidden = true;
    cfg.toast_sound_enabled = true;
    cfg.toast_sound_id = "自定义预警";
    const int saved_alert_seconds = cfg.time_alert_seconds;
    cfg.time_alert_seconds = 17;
    cfg.map_hotkey_mod = 0x0002 | 0x0001; // Ctrl + Alt
    cfg.map_hotkey_vk = 'M';
    cfg.map_shortcut = AppConfig::FormatHotkey(cfg.map_hotkey_mod, cfg.map_hotkey_vk);
    cfg.lock_hotkey_mod = 0x0002 | 0x0001;
    cfg.lock_hotkey_vk = 'L';
    cfg.lock_shortcut = AppConfig::FormatHotkey(cfg.lock_hotkey_mod, cfg.lock_hotkey_vk);
    cfg.artifact_hotkey_mod = 0x0002 | 0x0001;
    cfg.artifact_hotkey_vk = 'A';
    cfg.show_artifact_shortcut = AppConfig::FormatHotkey(cfg.artifact_hotkey_mod, cfg.artifact_hotkey_vk);
    cfg.table_font_size = 16;
    cfg.mutator_alert_seconds = 45;
    cfg.mutator_duration_seconds = 8;
    cfg.mutator_toast_position_y = 0.65f;
    cfg.artifact_scale_ratio = 0.85f;
    cfg.artifact_opacity = 0.75f;
    cfg.toast_show_border = false;
    cfg.toast_opacity = 0.65f;
    cfg.artifact_positions["custom_test_map"] = { 0.42f, 0.58f, 45, 45 };

    cfg.Save("test_config.json");
    cfg.toast_when_hidden = false; // Reset
    cfg.toast_sound_enabled = false;
    cfg.toast_sound_id = AppConfig::default_toast_sound_id;
    cfg.time_alert_seconds = saved_alert_seconds;
    AppConfig test_cfg;
    bool loaded = test_cfg.Load("test_config.json");
    TEST_ASSERT(loaded, "Config should load successfully from test_config.json");
    TEST_ASSERT(test_cfg.config_version == 2, "Reloaded config_version should be 2");
    TEST_ASSERT(test_cfg.NeedsMigration() == false, "Reloaded config should not need migration");
    TEST_ASSERT(test_cfg.current_region == cfg.current_region, "Reloaded region should match");
    TEST_ASSERT(test_cfg.time_alert_seconds == 17, "Reloaded wave warning lead time should match");
    TEST_ASSERT(test_cfg.toast_when_hidden == true, "Reloaded toast_when_hidden should match true");
    TEST_ASSERT(test_cfg.toast_sound_enabled && test_cfg.toast_sound_id == "自定义预警",
                "Custom Toast sound names should survive save and reload");
    TEST_ASSERT(test_cfg.toast_text_color.size() == 3, "Reloaded toast_text_color should have 3 components");
    TEST_ASSERT(test_cfg.toast_border_color.size() == 3, "Reloaded toast_border_color should have 3 components");
    TEST_ASSERT(test_cfg.toast_show_border == false, "Reloaded toast_show_border should match");
    TEST_ASSERT(std::abs(test_cfg.toast_opacity - 0.65f) < 0.01f, "Reloaded toast_opacity should match");
    TEST_ASSERT(test_cfg.map_shortcut == "Ctrl + Alt + M", "Reloaded map_shortcut should match");
    TEST_ASSERT(test_cfg.lock_shortcut == "Ctrl + Alt + L", "Reloaded lock_shortcut should match");
    TEST_ASSERT(test_cfg.show_artifact_shortcut == "Ctrl + Alt + A", "Reloaded show_artifact_shortcut should match");
    TEST_ASSERT(test_cfg.map_hotkey_mod == (0x0002 | 0x0001), "Reloaded map_hotkey_mod should match");
    TEST_ASSERT(test_cfg.map_hotkey_vk == 'M', "Reloaded map_hotkey_vk should match");
    TEST_ASSERT(test_cfg.table_font_size == 16, "Reloaded table_font_size should match");
    TEST_ASSERT(test_cfg.mutator_alert_seconds == 45, "Reloaded mutator_alert_seconds should match");
    TEST_ASSERT(test_cfg.mutator_duration_seconds == 8, "Reloaded mutator_duration_seconds should match");
    TEST_ASSERT(std::abs(test_cfg.mutator_toast_position_y - 0.65f) < 0.01f, "Reloaded mutator_toast_position_y should match");
    TEST_ASSERT(std::abs(test_cfg.artifact_scale_ratio - 0.85f) < 0.01f, "Reloaded artifact_scale_ratio should match");
    TEST_ASSERT(std::abs(test_cfg.artifact_opacity - 0.75f) < 0.01f, "Reloaded artifact_opacity should match");
    TEST_ASSERT(test_cfg.artifact_positions.find("custom_test_map") != test_cfg.artifact_positions.end(), "Reloaded custom artifact position should exist");
    TEST_ASSERT(std::abs(test_cfg.artifact_positions["custom_test_map"].x_ratio - 0.42f) < 0.01f, "Reloaded artifact x_ratio match");
    test_cfg.ResetToResolutionDefaults(1920, 1080);
    TEST_ASSERT(test_cfg.time_alert_seconds == 30, "Restoring defaults should reset the wave warning lead time");
    TEST_ASSERT(!test_cfg.toast_sound_enabled && test_cfg.toast_sound_id == AppConfig::default_toast_sound_id,
                "Restoring defaults should reset the Toast sound settings");
    // A destination that cannot be replaced must retain its previous contents.
    HANDLE locked_config = CreateFileA("test_config.json", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                       nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    TEST_ASSERT(locked_config != INVALID_HANDLE_VALUE, "Test config should open for replacement test");
    cfg.table_font_size = 22;
    TEST_ASSERT(!cfg.Save("test_config.json"), "Save should report replacement failure");
    CloseHandle(locked_config);
    AppConfig preserved_cfg;
    TEST_ASSERT(preserved_cfg.Load("test_config.json") && preserved_cfg.table_font_size == 16,
                "Failed save should preserve the previous config");
    TEST_ASSERT(!cfg.Save("missing_test_directory/config.json"), "Save should report temporary file creation failure");
    remove("test_config.json");

    // Test legacy migration without config_version
    {
        std::ofstream legacy_out("legacy_config.json");
        legacy_out << "{\"main_window_width\": 173, \"main_window_height\": 340}\n";
        legacy_out.close();

        AppConfig legacy_cfg;
        TEST_ASSERT(legacy_cfg.Load("legacy_config.json"), "Legacy config should load");
        TEST_ASSERT(legacy_cfg.time_alert_seconds == 30, "Omitted wave warning lead time should default to 30");
        TEST_ASSERT(!legacy_cfg.toast_sound_enabled, "Legacy configs should keep new Toast sounds off");
        TEST_ASSERT(legacy_cfg.config_version == 0, "Unversioned legacy config should have config_version 0");
        TEST_ASSERT(legacy_cfg.NeedsMigration() == true, "Legacy config must require migration");
        legacy_cfg.MarkMigrated();
        TEST_ASSERT(legacy_cfg.config_version == 2, "Migrated config should be version 2");
        TEST_ASSERT(legacy_cfg.NeedsMigration() == false, "Migrated config should not need migration");
        remove("legacy_config.json");
    }

    for (const auto& [value, expected] : std::vector<std::pair<const char*, int>>{
             {"-1", 5}, {"18446744073709551615", 30}, {"\"bad\"", 30}}) {
        std::ofstream out("test_config.json");
        out << "{\"time_alert_seconds\":" << value << ",\"toast_allowed\":false}";
        out.close();
        AppConfig lead_time_cfg;
        TEST_ASSERT(lead_time_cfg.Load("test_config.json"), "Invalid lead time must not abort config loading");
        TEST_ASSERT(lead_time_cfg.time_alert_seconds == expected, "Lead time must be clamped or defaulted");
        TEST_ASSERT(!lead_time_cfg.toast_allowed, "Settings after lead time should still load");
    }
    remove("test_config.json");

    // Invalid legacy function keys must not interrupt loading subsequent fields.
    {
        unsigned int mod = 7, vk = 42;
        TEST_ASSERT(!AppConfig::ParseHotkey("Ctrl + F999999999999999999999", mod, vk), "Oversized function key should be rejected");
        TEST_ASSERT(mod == 7 && vk == 42, "Failed parse should leave outputs unchanged");
        TEST_ASSERT(!AppConfig::ParseHotkey("Ctrl + F1garbage", mod, vk), "Function key with trailing text should be rejected");
        TEST_ASSERT(AppConfig::ParseHotkey("Ctrl + F24", mod, vk) && mod == MOD_CONTROL && vk == VK_F24, "F24 should parse");

        std::ofstream legacy_out("legacy_bad_hotkey.json");
        legacy_out << R"({"map_shortcut":"Ctrl + F999999999999999999999","lock_shortcut":"Ctrl + F2","main_window_width":173})";
        legacy_out.close();
        AppConfig legacy_cfg;
        const unsigned int original_mod = legacy_cfg.map_hotkey_mod;
        const unsigned int original_vk = legacy_cfg.map_hotkey_vk;
        TEST_ASSERT(legacy_cfg.Load("legacy_bad_hotkey.json"), "Malformed legacy hotkey should not abort config loading");
        TEST_ASSERT(legacy_cfg.map_hotkey_mod == original_mod && legacy_cfg.map_hotkey_vk == original_vk, "Malformed hotkey should retain previous binding");
        TEST_ASSERT(legacy_cfg.lock_hotkey_mod == MOD_CONTROL && legacy_cfg.lock_hotkey_vk == VK_F2, "Later hotkey should load");
        TEST_ASSERT(legacy_cfg.main_window_width == 173, "Later config fields should load");
        remove("legacy_bad_hotkey.json");
    }

    // Test Resolution Defaults
    {
        int mw, mh, th, sw, sh;
        float fs, ts;
        // 1080p
        AppConfig::GetResolutionDefaults(1920, 1080, mw, mh, th, fs, ts, sw, sh);
        TEST_ASSERT(mw == 180, "1080p main window width should be 180");
        TEST_ASSERT(mh == 350, "1080p main window height should be 350");
        TEST_ASSERT(th == 235, "1080p table height should be 235");
        TEST_ASSERT(std::abs(fs - 1.0f) < 0.05f, "1080p font scale should be 1.0");
        TEST_ASSERT(sw == 420, "1080p setting width should be 420");
        TEST_ASSERT(sh == 660, "1080p setting height should be 660");

        // 2K (2560x1440)
        AppConfig::GetResolutionDefaults(2560, 1440, mw, mh, th, fs, ts, sw, sh);
        TEST_ASSERT(mw > 230 && mw < 250, "2K main window width should scale with width ratio");
        TEST_ASSERT(mh > 450 && mh < 480, "2K main window height should scale");
        TEST_ASSERT(std::abs(fs - 1.0f) < 0.05f, "2K user font scale baseline should be 1.0f");
        TEST_ASSERT(ts >= 1.7f, "2K toast scale should scale");
        TEST_ASSERT(sw > 490, "2K setting width should be > 490");
        TEST_ASSERT(sh > 750, "2K setting height should be > 750");

        // 4K (3840x2160)
        AppConfig::GetResolutionDefaults(3840, 2160, mw, mh, th, fs, ts, sw, sh);
        TEST_ASSERT(mw == 360, "4K main window width should be 360");
        TEST_ASSERT(mh == 700, "4K main window height should be 700");
        TEST_ASSERT(std::abs(fs - 1.0f) < 0.05f, "4K user font scale baseline should be 1.0f");
        TEST_ASSERT(std::abs(ts - 2.8f) < 0.05f, "4K toast scale should be 2.8");
        TEST_ASSERT(sw == 840, "4K setting width should be 840");
        TEST_ASSERT(sh == 1320, "4K setting height should be 1320");

        // Ultrawide (3440x1440) should use 16:9 equivalent to avoid inflating
        AppConfig::GetResolutionDefaults(3440, 1440, mw, mh, th, fs, ts, sw, sh);
        TEST_ASSERT(mw > 230 && mw < 250, "Ultrawide 1440p should use 16:9 equivalent width ratio");
    }

    {
        AppConfig startup;
        TEST_ASSERT(startup.LoadForDisplay(3840, 2160, 144, "config.json"), "Load packaged defaults");
        TEST_ASSERT(startup.main_window_width == 360 && startup.main_window_height == 700 &&
                    startup.table_height == 470, "Fresh 4K install scales HUD and schedule together");
        TEST_ASSERT(!startup.LoadForDisplay(2880, 1800, 192, "missing_test_directory/config.json"),
                    "Missing config uses computed dimensions");
        TEST_ASSERT(startup.main_window_width == 360 && startup.main_window_height == 700 &&
                    startup.table_height == 470, "200% DPI needs room for larger fonts");
        startup.main_window_width = 412;
        TEST_ASSERT(startup.Save("startup_test.json"), "Save customized HUD");
        AppConfig restored;
        TEST_ASSERT(restored.LoadForDisplay(1920, 1080, 96, "startup_test.json"), "Reload customized HUD");
        TEST_ASSERT(restored.main_window_width == 412 && restored.main_window_height == 700 &&
                    restored.table_height == 470, "Saved dimensions override display defaults");
        std::remove("startup_test.json");
    }

    // Test artifact_scale_ratio range clamping on load
    {
        std::ofstream range_out("range_config.json");
        range_out << "{\"artifact_scale_ratio\": -5.0, \"artifact_opacity\": 99.0}\n";
        range_out.close();

        AppConfig clamp_cfg;
        TEST_ASSERT(clamp_cfg.Load("range_config.json"), "Range config should load");
        TEST_ASSERT(std::abs(clamp_cfg.artifact_scale_ratio - 0.1f) < 0.001f, "Negative artifact_scale_ratio should clamp to 0.1f");
        TEST_ASSERT(std::abs(clamp_cfg.artifact_opacity - 1.0f) < 0.001f, "Excessive artifact_opacity should clamp to 1.0f");
        remove("range_config.json");

        std::ofstream high_out("high_config.json");
        high_out << "{\"artifact_scale_ratio\": 150.0, \"artifact_opacity\": -0.5}\n";
        high_out.close();

        TEST_ASSERT(clamp_cfg.Load("high_config.json"), "High config should load");
        TEST_ASSERT(std::abs(clamp_cfg.artifact_scale_ratio - 3.0f) < 0.001f, "Excessive artifact_scale_ratio should clamp to 3.0f");
        TEST_ASSERT(std::abs(clamp_cfg.artifact_opacity - 0.1f) < 0.001f, "Negative artifact_opacity should clamp to 0.1f");
        remove("high_config.json");
    }

    // Test ResetToResolutionDefaults clears custom artifact positions
    {
        AppConfig reset_cfg;
        reset_cfg.artifact_positions["custom_marker_1"] = { 0.1f, 0.2f, 30, 30 };
        reset_cfg.artifact_positions["custom_marker_2"] = { 0.5f, 0.5f, 50, 50 };
        TEST_ASSERT(reset_cfg.artifact_positions.find("custom_marker_1") != reset_cfg.artifact_positions.end(), "Custom marker should exist before reset");
        TEST_ASSERT(reset_cfg.artifact_positions.size() == 8, "Should have 6 defaults + 2 custom = 8");

        reset_cfg.ResetToResolutionDefaults(1920, 1080);
        TEST_ASSERT(reset_cfg.artifact_positions.find("custom_marker_1") == reset_cfg.artifact_positions.end(), "Custom marker 1 should be cleared after reset");
        TEST_ASSERT(reset_cfg.artifact_positions.find("custom_marker_2") == reset_cfg.artifact_positions.end(), "Custom marker 2 should be cleared after reset");
        TEST_ASSERT(reset_cfg.artifact_positions.size() == 6, "Should only have 6 default positions after reset");
        TEST_ASSERT(reset_cfg.artifact_positions.find("死亡摇篮") != reset_cfg.artifact_positions.end(), "Default position should exist");
        TEST_ASSERT(reset_cfg.artifact_positions.find("熔火危机") != reset_cfg.artifact_positions.end(), "Default position should exist");
    }
}

void TestToastSounds() {
    std::cout << "Running TestToastSounds..." << std::endl;
    namespace fs = std::filesystem;
    const fs::path source = "resources/sound/correct-answer.wav";
    ToastSound::Load();
    const auto* bundled = ToastSound::GetOption("correct-answer");
    TEST_ASSERT(bundled && bundled->id == "correct-answer" && fs::equivalent(bundled->path, source),
                "Existing sound selection should resolve to the external WAV");

    const auto directory = fs::temp_directory_path() / ("sc2-toast-sound-" + std::to_string(GetCurrentProcessId()));
    ToastSound::Load(directory);
    TEST_ASSERT(ToastSound::GetOptions().empty() && !ToastSound::GetOption("correct-answer"),
                "A missing directory should have no playable sound");

    fs::create_directory(directory);
    const auto custom = directory / L"自定义预警.WAV";
    const auto fallback = directory / L"another.wav";
    fs::copy_file(source, custom);
    fs::copy_file(source, fallback);
    fs::copy_file(source, directory / L"ignore.txt");
    fs::create_directory(directory / L"folder.wav");
    ToastSound::Load(directory);
    const auto* selected = ToastSound::GetOption("自定义预警");
    TEST_ASSERT(ToastSound::GetOptions().size() == 2 && selected && selected->path == custom,
                "Reload should discover Unicode WAV names and ignore other files and folders");

    fs::remove(custom);
    ToastSound::Load(directory);
    selected = ToastSound::GetOption("自定义预警");
    TEST_ASSERT(selected && selected->path == fallback, "A deleted selection should fall back to another WAV");

    fs::remove(fallback);
    ToastSound::Load(directory);
    TEST_ASSERT(ToastSound::GetOptions().empty() && !ToastSound::GetOption("自定义预警"),
                "Deleting all WAVs should leave no playable selection");
    ToastSound::Play("自定义预警");
    fs::remove_all(directory);
    ToastSound::Load();
}

void TestMapDetector() {
    std::cout << "Running TestMapDetector..." << std::endl;
    MapDetector& detector = MapDetector::Instance();

    // 1. 升格之恋 (9 players, P6: Ji'nara, P8: Slayn Elemental)
    {
        std::vector<PlayerInfo> players(9);
        players[6].name = "吉娜拉";
        players[8].name = "斯雷恩元素生物";
        std::string res = detector.Identify(players);
        TEST_ASSERT(res == "升格之恋", "Should identify 升格之恋");

        // Test English
        players[6].name = "Ji'nara";
        players[8].name = "Slayn Elemental";
        TEST_ASSERT(detector.Identify(players) == "升格之恋", "Should identify 升格之恋 with English names");

        // Test Russian
        players[6].name = "Джи-нара";
        players[8].name = "Элементаль Слейна";
        TEST_ASSERT(detector.Identify(players) == "升格之恋", "Should identify 升格之恋 with Russian names");
    }

    // 2. 死亡摇篮 (6 players, P4: Amons Spezialkräfte, P5: Amons Spezialkräfte)
    {
        std::vector<PlayerInfo> players(6);
        players[4].name = "埃蒙的特战队";
        players[5].name = "埃蒙的特战队";
        TEST_ASSERT(detector.Identify(players) == "死亡摇篮", "Should identify 死亡摇篮");
    }

    // 3. 亡者之夜 (7 players, P4: Infested / 感染体, P5: Sensor Tower / 感应塔)
    {
        std::vector<PlayerInfo> players(7);
        players[4].name = "感染体";
        players[5].name = "感应塔";
        TEST_ASSERT(detector.Identify(players) == "亡者之夜", "Should identify 亡者之夜");
    }

    // 4. 天界封锁 (4 players, P2: Amon's Forces, P3: Amon's Forces)
    {
        std::vector<PlayerInfo> players(4);
        players[2].name = "埃蒙的部队";
        players[3].name = "埃蒙的部队";
        TEST_ASSERT(detector.Identify(players) == "天界封锁", "Should identify 天界封锁");
    }

    // 5. 净网行动 (6 players, P2: Purifier Hologram, P4: Megalith)
    {
        std::vector<PlayerInfo> players(6);
        players[2].name = "净化者全息投影";
        players[4].name = "麦加利斯";
        TEST_ASSERT(detector.Identify(players) == "净网行动", "Should identify 净网行动");
    }

    // 6. 营救矿工 (11 players, P7 & P9: Kel-Morian Miners)
    {
        std::vector<PlayerInfo> players(11);
        players[7].name = "凯莫瑞安矿工";
        players[9].name = "凯莫瑞安矿工";
        TEST_ASSERT(detector.Identify(players) == "营救矿工", "Should identify 营救矿工");
    }

    // 7. 机会渺茫 (6 players, P4: Terrazine, P5: Egon Stetmann)
    {
        std::vector<PlayerInfo> players(6);
        players[4].name = "地嗪";
        players[5].name = "艾贡·斯台特曼";
        TEST_ASSERT(detector.Identify(players) == "机会渺茫", "Should identify 机会渺茫");
    }

    // 8. 湮灭快车 (7 players, P5 & P6: Amon's Forces)
    {
        std::vector<PlayerInfo> players(7);
        players[5].name = "埃蒙的部队";
        players[6].name = "埃蒙的部队";
        TEST_ASSERT(detector.Identify(players) == "湮灭快车", "Should identify 湮灭快车");
    }

    // 9. 聚铁成兵 (6 players, P4: Balius, P5: Moebius Train)
    {
        std::vector<PlayerInfo> players(6);
        players[4].name = "巴利俄斯";
        players[5].name = "莫比斯列车";
        TEST_ASSERT(detector.Identify(players) == "聚铁成兵", "Should identify 聚铁成兵");
    }

    // 10. 克哈裂痕 (6 players, P4: Void Shard, P5: Pirates)
    {
        std::vector<PlayerInfo> players(6);
        players[4].name = "虚空碎片";
        players[5].name = "海盗";
        TEST_ASSERT(detector.Identify(players) == "克哈裂痕", "Should identify 克哈裂痕");
    }

    // 11. 黑暗杀星 (8 players, P6: Amon's Forces, P7: Evacuees)
    {
        std::vector<PlayerInfo> players(8);
        players[6].name = "埃蒙的部队";
        players[7].name = "待救者";
        TEST_ASSERT(detector.Identify(players) == "黑暗杀星", "Should identify 黑暗杀星");
    }

    // 12. 往日神庙-A & 往日神庙-B (9 players, P6: Temple, P8: Rocks)
    {
        std::vector<PlayerInfo> players(9);
        players[6].name = "神庙";
        players[8].name = "岩石";
        std::string resA = detector.Identify(players, "往日神庙-A");
        TEST_ASSERT(resA == "往日神庙-A", "Should identify 往日神庙-A with hint");
        std::string resB = detector.Identify(players, "往日神庙-B");
        TEST_ASSERT(resB == "往日神庙-B", "Should identify 往日神庙-B with hint");
    }

    // 13. 熔火危机 (8 players, P6: Molten Salamander, P7: Civilians)
    {
        std::vector<PlayerInfo> players(8);
        players[6].name = "熔岩巨蜥";
        players[7].name = "平民";
        TEST_ASSERT(detector.Identify(players) == "熔火危机", "Should identify 熔火危机");
    }

    // 14. 虚空降临 (7 players, P5: Warp Conduit, P6: Scientific Research Team)
    {
        std::vector<PlayerInfo> players(7);
        players[5].name = "时空航道";
        players[6].name = "科研队伍";
        TEST_ASSERT(detector.Identify(players) == "虚空降临", "Should identify 虚空降临");
    }

    // 15. 虚空撕裂-左 & 虚空撕裂-右 (6 players, P4: Amon's Forces, P5: Sgt. Hammer's Forces)
    {
        std::vector<PlayerInfo> players(6);
        players[4].name = "埃蒙的部队";
        players[5].name = "重锤军士的部队";
        std::string resL = detector.Identify(players, "虚空撕裂-左");
        TEST_ASSERT(resL == "虚空撕裂-左", "Should identify 虚空撕裂-左 with hint");
        std::string resR = detector.Identify(players, "虚空撕裂-右");
        TEST_ASSERT(resR == "虚空撕裂-右", "Should identify 虚空撕裂-右 with hint");
    }

    // Mismatched player count
    {
        std::vector<PlayerInfo> players(2); // 1v1 ladder
        TEST_ASSERT(detector.Identify(players).empty(), "2-player ladder game should return empty");
    }
}

void TestScheduleManager() {
    std::cout << "Running TestScheduleManager..." << std::endl;
    ScheduleManager& sm = ScheduleManager::Instance();

    // Time parsing
    TEST_ASSERT(sm.ParseTimeToSeconds("03:15") == 195, "03:15 should be 195 seconds");
    TEST_ASSERT(sm.ParseTimeToSeconds("0:45") == 45, "0:45 should be 45 seconds");
    TEST_ASSERT(sm.ParseTimeToSeconds("1:00:00") == 3600, "1:00:00 should be 3600 seconds");
    TEST_ASSERT(sm.FormatSecondsToTime(195) == "03:15", "195 seconds should format to 03:15");
    TEST_ASSERT(sm.FormatSecondsToTime(3665) == "01:01:05", "3665 seconds should format to 01:01:05");

    // Load Maps
    sm.LoadAllMaps("zh");
    const auto& maps = sm.GetMapList();
    TEST_ASSERT(maps.size() == 17, "Should load all 17 coop map schedules");

    // Check specific schedule (往日神庙-A)
    const auto& rows = sm.GetSchedule("往日神庙-A");
    TEST_ASSERT(!rows.empty(), "往日神庙-A schedule should have rows");
    TEST_ASSERT(rows[0].time_text == "3:00", "First event time should be 3:00");
    TEST_ASSERT(rows[0].tier == "T1", "First event tier should be T1");

    // Check hybrid parsing in 往日神庙-A row at 6:00
    bool found_hybrid = false;
    for (const auto& r : rows) {
        if (!r.hybrids.empty()) {
            found_hybrid = true;
            TEST_ASSERT(r.hybrids[0].first.find("hybrid") != std::string::npos, "Hybrid name should contain 'hybrid'");
            break;
        }
    }
    TEST_ASSERT(found_hybrid, "Should parse hybrid units in schedule rows");

    // Variant detection
    MapVariant varA;
    TEST_ASSERT(sm.GetVariant("往日神庙-A", varA), "往日神庙-A should have variant");
    TEST_ASSERT(varA.type == "AB", "Variant type should be AB");
    TEST_ASSERT(varA.current_suffix == "A", "Current suffix should be A");

    std::string switchedA = sm.SwitchVariant("往日神庙-A");
    TEST_ASSERT(switchedA == "往日神庙-B", "Switching 往日神庙-A should give 往日神庙-B");

    // Base name without suffix fallback
    std::string switchedBase = sm.SwitchVariant("往日神庙");
    TEST_ASSERT(switchedBase == "往日神庙-B", "Switching 往日神庙 (base) should give 往日神庙-B");

    MapVariant varL;
    TEST_ASSERT(sm.GetVariant("虚空撕裂-左", varL), "虚空撕裂-左 should have variant");
    TEST_ASSERT(varL.type == "LR", "Variant type should be LR");
    std::string switchedL = sm.SwitchVariant("虚空撕裂-左");
    TEST_ASSERT(switchedL == "虚空撕裂-右", "Switching 虚空撕裂-左 should give 虚空撕裂-右");

    std::string switchedBaseL = sm.SwitchVariant("虚空撕裂");
    TEST_ASSERT(switchedBaseL == "虚空撕裂-左" || switchedBaseL == "虚空撕裂-右", "Switching 虚空撕裂 (base) should cycle variant");

    // English mode and cross-language variant switching tests
    sm.LoadAllMaps("en");
    TEST_ASSERT(sm.GetMapList().size() == 17, "Should load 17 maps in English mode");
    TEST_ASSERT(sm.GetCanonicalMapId("升格之恋") == "chain_of_ascension", "升格之恋 should map to chain_of_ascension");
    TEST_ASSERT(sm.GetMapDisplayName("升格之恋", "en") == "Chain of Ascension", "升格之恋 in en should be Chain of Ascension");
    TEST_ASSERT(sm.GetMapDisplayName("Chain of Ascension", "zh") == "升格之恋", "Chain of Ascension in zh should be 升格之恋");

    // Auto-detected Chinese map name requesting English schedule
    const auto& en_rows = sm.GetSchedule("升格之恋");
    TEST_ASSERT(!en_rows.empty(), "Should get schedule for 升格之恋 even in en mode");

    // Switching variant in English mode
    std::string switchedEnA = sm.SwitchVariant("Temple of the Past-A");
    TEST_ASSERT(switchedEnA == "Temple of the Past-B", "Switching Temple of the Past-A should give Temple of the Past-B");
    std::string switchedEnFromZh = sm.SwitchVariant("往日神庙-A");
    TEST_ASSERT(switchedEnFromZh == "Temple of the Past-B", "Switching 往日神庙-A in en mode should switch to Temple of the Past-B");

    std::string switchedEnL = sm.SwitchVariant("Void Thrashing-Left");
    TEST_ASSERT(switchedEnL == "Void Thrashing-Right", "Switching Void Thrashing-Left should give Void Thrashing-Right");

    // Restore to zh
    sm.LoadAllMaps("zh");
}

void TestTroopManager() {
    std::cout << "Running TestTroopManager..." << std::endl;
    TroopManager& tm = TroopManager::Instance();
    tm.LoadAllTroops();

    const auto& list = tm.GetTroopList();
    TEST_ASSERT(!list.empty(), "Troop list should not be empty");

    // Test terran classic_infantry
    std::vector<std::string> t1 = tm.GetUnitsForTier("classic_infantry-旧世步兵团", 1);
    TEST_ASSERT(!t1.empty(), "Classic infantry T1 should have units");
    TEST_ASSERT(t1[0] == "marine", "T1 unit should be marine");

    std::vector<std::string> t3 = tm.GetUnitsForTier("classic_infantry-旧世步兵团", 3);
    TEST_ASSERT(t3.size() == 3, "Classic infantry T3 should have 3 units: marine, medic, firebat");

    std::string race = tm.GetRaceForTroop("classic_infantry-旧世步兵团");
    TEST_ASSERT(race == "terran", "Race should be terran");
}

void TestMutatorManager() {
    std::cout << "Running TestMutatorManager..." << std::endl;
    MutatorManager& mm = MutatorManager::Instance();
    mm.LoadAllMutators();

    TEST_ASSERT(mm.GetTypes().size() == 5, "There should be 5 mutator types");
    mm.SetMutatorEnabled("bombbots", true);
    TEST_ASSERT(mm.IsMutatorEnabled("bombbots"), "bombbots should be enabled");

    // In bombbots.txt, first spawn is 2:30 (150 seconds)
    // If current time is 125 seconds (25s before 150), it should alert!
    mm.ResetAlerts();
    mm.Update(125, 0.5f);
    const auto& alerts = mm.GetActiveAlerts();
    TEST_ASSERT(!alerts.empty(), "Should trigger active alert when within 30s");
    TEST_ASSERT(alerts[0].mutator_type == "bombbots", "Alert type should be bombbots");

    // Second update at 126s: should not duplicate alert for the same 150s point
    mm.Update(126, 0.5f);
    TEST_ASSERT(alerts.size() == 1, "Alert should not duplicate for the same time point");

    mm.SetMutatorEnabled("bombbots", false);
    TEST_ASSERT(!mm.IsMutatorEnabled("bombbots"), "bombbots should be disabled");

    // Test non-in-game alert suppression
    mm.ResetAlerts();
    mm.SetMutatorEnabled("bombbots", true);
    mm.Update(125, 0.5f, false); // is_in_game = false
    TEST_ASSERT(mm.GetActiveAlerts().empty(), "Non-in-game state must not trigger mutator alert");

    // Now become in-game: should trigger properly without being previously consumed
    mm.Update(125, 0.5f, true); // is_in_game = true
    TEST_ASSERT(!mm.GetActiveAlerts().empty(), "In-game state should trigger mutator alert");
    mm.SetMutatorEnabled("bombbots", false);
    mm.ResetAlerts();
}

void TestCommanderManager() {
    std::cout << "Running TestCommanderManager..." << std::endl;
    CommanderManager& cm = CommanderManager::Instance();
    cm.LoadConfig();

    const auto& grid = cm.GetAvatarGrid();
    TEST_ASSERT(grid.size() == 2, "Avatar grid should have 2 rows");
    TEST_ASSERT(grid[0].size() == 10, "Row 1 should have 10 commanders");
    TEST_ASSERT(grid[1].size() == 8, "Row 2 should have 8 commanders");

    // Check Raynor URLs
    std::string kr_url = cm.GetUrl("raynor", "KR");
    TEST_ASSERT(kr_url == "battlenet:://starcraft/map/3/148741", "Raynor KR url mismatch");
    std::string us_url = cm.GetUrl("raynor", "US");
    TEST_ASSERT(us_url == "battlenet:://starcraft/map/1/334863", "Raynor US url mismatch");

    // Check random picker with blacklist
    std::vector<std::string> blacklist = {
        "raynor", "kerrigan", "artanis", "swann", "zagara", "vorazun", "karax", "abathur", "alarak", "nova",
        "stukov", "fenix", "dehaka", "horner", "tychus", "zeratul", "stetmann"
    };
    // All blacklisted except mengsk
    std::string picked = cm.PickRandomCommander("KR", blacklist);
    TEST_ASSERT(picked == "mengsk", "Picked commander should be mengsk when others are blacklisted");

    // Replacement command format test
    std::string cmd = cm.GetReplacementCommand("raynor", "KR");
    TEST_ASSERT(cmd == "替换为raynor指挥官: battlenet:://starcraft/map/3/148741", "Replacement command format mismatch");

    // Clipboard test (attempts copy, gracefully handles headless non-desktop environment)
    bool copied = cm.CopyReplacementLink("raynor", "KR");
    if (!copied && GetLastError() == ERROR_ACCESS_DENIED) {
        std::cout << "  (Note: OpenClipboard returned ERROR_ACCESS_DENIED in headless WSL environment, command generation verified)" << std::endl;
        TEST_ASSERT(!cmd.empty(), "Command should be successfully generated");
    } else {
        TEST_ASSERT(copied, "CopyReplacementLink should succeed when clipboard is accessible");
    }
}

void TestTextureLoader() {
    std::cout << "Running TestTextureLoader (WIC decoding)..." << std::endl;
    // Test WIC decoding directly on the 6 WebP maps and PNG icons without needing full D3D device
    std::vector<std::string> maps = {
        "亡者之夜", "净网行动", "死亡摇篮", "湮灭快车", "熔火危机", "营救矿工"
    };

    IWICImagingFactory* pFactory = nullptr;
    HRESULT hr = CoInitialize(NULL);
    hr = CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                          IID_IWICImagingFactory, (LPVOID*)&pFactory);
    TEST_ASSERT(SUCCEEDED(hr), "WIC ImagingFactory should create");

    if (pFactory) {
        for (const auto& m : maps) {
            std::string path = "resources/artifacts/" + m + ".webp";
            int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
            std::wstring wpath(wlen, 0);
            MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, &wpath[0], wlen);

            IWICBitmapDecoder* pDecoder = nullptr;
            hr = pFactory->CreateDecoderFromFilename(wpath.c_str(), NULL, GENERIC_READ,
                                                    WICDecodeMetadataCacheOnDemand, &pDecoder);
            TEST_ASSERT(SUCCEEDED(hr), ("Failed to decode WebP artifact: " + path).c_str());

            if (pDecoder) {
                IWICBitmapFrameDecode* pFrame = nullptr;
                hr = pDecoder->GetFrame(0, &pFrame);
                TEST_ASSERT(SUCCEEDED(hr), "GetFrame 0 should succeed");
                if (pFrame) {
                    UINT w = 0, h = 0;
                    pFrame->GetSize(&w, &h);
                    TEST_ASSERT(w > 500 && h > 400, "WebP map should have valid dimensions");
                    pFrame->Release();
                }
                pDecoder->Release();
            }
        }

        // Test hybrid troop webp icons
        std::vector<std::string> hybrid_icons = {
            "hybridbehemoth", "hybriddestroyer", "hybridnemesis"
        };
        for (const auto& hi : hybrid_icons) {
            std::string path = "ico/troops/hybrid/" + hi + ".webp";
            int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
            std::wstring wpath(wlen, 0);
            MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, &wpath[0], wlen);

            IWICBitmapDecoder* pDecoder = nullptr;
            hr = pFactory->CreateDecoderFromFilename(wpath.c_str(), NULL, GENERIC_READ,
                                                    WICDecodeMetadataCacheOnDemand, &pDecoder);
            TEST_ASSERT(SUCCEEDED(hr), ("Failed to decode hybrid WebP: " + path).c_str());
            if (pDecoder) pDecoder->Release();
        }

        // Test ikun.png
        {
            IWICBitmapDecoder* pDecoder = nullptr;
            hr = pFactory->CreateDecoderFromFilename(L"ico/ikun.png", NULL, GENERIC_READ,
                                                    WICDecodeMetadataCacheOnDemand, &pDecoder);
            TEST_ASSERT(SUCCEEDED(hr), "Failed to decode ico/ikun.png");
            if (pDecoder) pDecoder->Release();
        }

        pFactory->Release();
    }
    CoUninitialize();
}

void TestArtifactViewer() {
    std::cout << "Running TestArtifactViewer..." << std::endl;
    ArtifactViewer& av = ArtifactViewer::Instance();

    // 6 Zeratul maps have artifacts
    TEST_ASSERT(av.HasArtifact("死亡摇篮"), "死亡摇篮 should have artifact");
    TEST_ASSERT(av.HasArtifact("亡者之夜"), "亡者之夜 should have artifact");
    TEST_ASSERT(av.HasArtifact("湮灭快车"), "湮灭快车 should have artifact");
    TEST_ASSERT(av.HasArtifact("净网行动"), "净网行动 should have artifact");
    TEST_ASSERT(av.HasArtifact("营救矿工"), "营救矿工 should have artifact");
    TEST_ASSERT(av.HasArtifact("熔火危机"), "熔火危机 should have artifact");

    // English names
    TEST_ASSERT(av.HasArtifact("Cradle of Death"), "Cradle of Death should have artifact");
    TEST_ASSERT(av.HasArtifact("Dead of Night"), "Dead of Night should have artifact");

    // Other maps MUST NOT have artifacts
    TEST_ASSERT(!av.HasArtifact("克哈裂痕"), "克哈裂痕 should NOT have artifact");
    TEST_ASSERT(!av.HasArtifact("往日神庙-A"), "往日神庙-A should NOT have artifact");
    TEST_ASSERT(!av.HasArtifact("往日神庙-B"), "往日神庙-B should NOT have artifact");
    TEST_ASSERT(!av.HasArtifact("天界封锁"), "天界封锁 should NOT have artifact");
    TEST_ASSERT(!av.HasArtifact("虚空撕裂-左"), "虚空撕裂-左 should NOT have artifact");
    TEST_ASSERT(!av.HasArtifact("黑暗杀星"), "黑暗杀星 should NOT have artifact");

    // Resolution: non-artifact maps MUST resolve to empty string (no fallback to default image!)
    TEST_ASSERT(av.ResolveArtifactMap("克哈裂痕").empty(), "ResolveArtifactMap on non-artifact map must return empty string");
    TEST_ASSERT(av.ResolveArtifactMap("往日神庙-A").empty(), "ResolveArtifactMap on non-artifact map must return empty string");
    TEST_ASSERT(av.ResolveArtifactMap("天界封锁").empty(), "ResolveArtifactMap on non-artifact map must return empty string");

    // Artifact maps resolve to canonical names
    TEST_ASSERT(av.ResolveArtifactMap("亡者之夜") == "亡者之夜", "ResolveArtifactMap 亡者之夜");
    TEST_ASSERT(av.ResolveArtifactMap("Dead of Night") == "亡者之夜", "ResolveArtifactMap Dead of Night");
    TEST_ASSERT(av.ResolveArtifactMap("死亡摇篮") == "死亡摇篮", "ResolveArtifactMap 死亡摇篮");

    // Exercise the window against a known artifact map and a non-artifact map.
    const HRESULT com_result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    av.Init(GetModuleHandleW(nullptr));
    av.Toggle("死亡摇篮");
    TEST_ASSERT(av.IsVisible(), "Artifact map should show the viewer");
    av.Toggle("死亡摇篮");
    TEST_ASSERT(!av.IsVisible(), "Second toggle should hide the viewer");
    av.Toggle("往日神庙-A");
    TEST_ASSERT(!av.IsVisible(), "Non-artifact map should not show the viewer");
    av.Shutdown();
    if (SUCCEEDED(com_result)) CoUninitialize();
}

void TestSc2Client() {
    std::cout << "Running TestSc2Client..." << std::endl;
    Sc2Client& client = Sc2Client::Instance();

    // 1. Process valid in-game JSON
    std::string valid_game = R"({
        "displayTime": 150.5,
        "map": "往日神庙-A",
        "players": [
            {"id": 1, "name": "Player1", "type": "user", "race": "terran"},
            {"id": 2, "name": "Player2", "type": "user", "race": "protoss"},
            {"id": 6, "name": "神庙", "type": "computer", "race": "protoss"},
            {"id": 8, "name": "岩石", "type": "computer", "race": "neutral"}
        ]
    })";
    std::string valid_ui = R"({"activeScreens": []})"; // in_game

    client.ProcessGameResponse(valid_game, valid_ui);
    Sc2GameState st = client.GetState();
    TEST_ASSERT(st.is_running == true, "State should be running for valid JSON");
    TEST_ASSERT(st.screen_state == "in_game", "Screen state should be in_game");
    TEST_ASSERT(st.current_seconds == 150, "Current seconds should be 150");
    TEST_ASSERT(st.players.size() == 4, "Players size should be 4");

    // 2. Process malformed / truncated JSON -> must reset state to unknown/not-running
    std::string malformed_game = "{\"displayTime\": 200.0, \"map\": "; // truncated!
    client.ProcessGameResponse(malformed_game, valid_ui);
    st = client.GetState();
    TEST_ASSERT(st.is_running == false, "State must be reset to not running on malformed JSON");
    TEST_ASSERT(st.screen_state == "unknown", "Screen state must be reset to unknown on malformed JSON");
    TEST_ASSERT(st.current_seconds == 0, "Current seconds must be reset to 0");
    TEST_ASSERT(st.players.empty(), "Players must be cleared on malformed JSON");

    // 3. Process empty game JSON -> reset state
    client.ProcessGameResponse("", "");
    st = client.GetState();
    TEST_ASSERT(st.is_running == false, "Empty game json must reset running state");
    TEST_ASSERT(st.screen_state == "unknown", "Empty game json must reset screen state");
}

void TestHotkeys() {
    std::cout << "Running TestHotkeys..." << std::endl;
    HotkeyManager& hm = HotkeyManager::Instance();
    HWND window = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE,
                                  nullptr, GetModuleHandleW(nullptr), nullptr);
    TEST_ASSERT(window != nullptr, "Hotkey tests need a Win32 message window");
    if (!window) return;

    const UINT mods = MOD_CONTROL | MOD_ALT | MOD_SHIFT;
    const int probe_id = 42;
    auto is_available = [&](UINT vk) {
        if (!RegisterHotKey(nullptr, probe_id, mods, vk)) return false;
        UnregisterHotKey(nullptr, probe_id);
        return true;
    };
    std::vector<UINT> keys;
    for (UINT vk = VK_F13; vk <= VK_F24 && keys.size() < 3; ++vk) {
        if (is_available(vk)) keys.push_back(vk);
    }
    TEST_ASSERT(keys.size() == 3, "Hotkey tests need three available combinations");
    if (keys.size() != 3) {
        DestroyWindow(window);
        return;
    }

    AppConfig& cfg = AppConfig::Instance();
    const AppConfig original = cfg;
    cfg.map_hotkey_mod = mods;
    cfg.map_hotkey_vk = keys[0];
    cfg.map_shortcut = AppConfig::FormatHotkey(mods, keys[0]);
    cfg.lock_hotkey_mod = mods;
    cfg.lock_hotkey_vk = keys[1];
    cfg.lock_shortcut = AppConfig::FormatHotkey(mods, keys[1]);
    cfg.artifact_hotkey_vk = 0;
    TEST_ASSERT(hm.RegisterAll(window), "Configured hotkeys should register on startup");
    TEST_ASSERT(!is_available(keys[0]) && !is_available(keys[1]), "Both initial hotkeys should be registered");
    TEST_ASSERT(hm.RegisterAll(nullptr), "Re-registering without a window should retain the existing window");
    TEST_ASSERT(!is_available(keys[0]) && !is_available(keys[1]), "Re-registration should retain both shortcuts");

    TEST_ASSERT(hm.Suspend(), "Hotkeys should suspend while recording");
    TEST_ASSERT(is_available(keys[0]) && is_available(keys[1]), "Recording should release existing shortcuts");
    TEST_ASSERT(hm.Resume(), "Cancelling recording should restore both hotkeys");
    TEST_ASSERT(!is_available(keys[0]) && !is_available(keys[1]), "Both shortcuts should work again after cancellation");

    TEST_ASSERT(hm.Suspend(), "Recording should suspend hotkeys again");
    AppConfig candidate = cfg;
    candidate.map_hotkey_vk = keys[1];
    candidate.map_shortcut = cfg.lock_shortcut;
    bool persisted = false;
    TEST_ASSERT(!hm.Apply(candidate, [&] { persisted = true; return true; }), "A duplicate shortcut should be rejected");
    TEST_ASSERT(!persisted && !is_available(keys[0]) && !is_available(keys[1]),
                "Rejected recording should restore old bindings without writing the configuration");

    candidate.map_hotkey_vk = keys[2];
    candidate.map_shortcut = AppConfig::FormatHotkey(mods, keys[2]);
    TEST_ASSERT(!hm.Apply(candidate, [] { return false; }), "A write failure should reject the new shortcut");
    TEST_ASSERT(!is_available(keys[0]) && !is_available(keys[1]) && is_available(keys[2]),
                "A write failure should leave the previous bindings active");
    TEST_ASSERT(hm.Apply(candidate, [&] {
        persisted = !is_available(keys[2]);
        return persisted;
    }), "A free shortcut should register before configuration is written");
    TEST_ASSERT(persisted && is_available(keys[0]) && !is_available(keys[1]) && !is_available(keys[2]),
                "Successful apply should replace only the changed shortcut");

    hm.UnregisterAll();
    const bool blocked = RegisterHotKey(nullptr, probe_id, mods, keys[1]) != FALSE;
    TEST_ASSERT(blocked, "Another owner should be able to reserve the lock shortcut");
    if (blocked) {
        TEST_ASSERT(!hm.RegisterAll(window) && hm.HasFailedHotkeys(), "An occupied startup shortcut should be reported");
        TEST_ASSERT(hm.Suspend() && hm.Resume() && hm.HasFailedHotkeys(),
                    "Cancelling recording should preserve the warning for an unavailable startup shortcut");
        TEST_ASSERT(hm.Apply(candidate, [] { return true; }) && !is_available(keys[2]),
                    "An unchanged startup conflict should allow the other binding to be updated");
        UnregisterHotKey(nullptr, probe_id);
    }
    hm.UnregisterAll();
    cfg = original;
    DestroyWindow(window);
}

void TestMultiMonitorToastPositioning() {
    std::cout << "Running TestMultiMonitorToastPositioning..." << std::endl;

    // 1. Primary 1080p monitor
    const RECT primary_mon = { 0, 0, 1920, 1080 };
    POINT p = ToastWindow::ComputePositionForMonitor(primary_mon, 600, 80, 0.18f);
    TEST_ASSERT(p.x == 660, "Toast should be horizontally centered on primary monitor");
    TEST_ASSERT(p.y == static_cast<int>(1080 * 0.18f), "Toast y should follow configured ratio on primary monitor");

    // 2. Right secondary 1440p monitor
    const RECT right_mon = { 1920, 0, 4480, 1440 };
    p = ToastWindow::ComputePositionForMonitor(right_mon, 600, 80, 0.25f);
    TEST_ASSERT(p.x == 1920 + (2560 - 600) / 2, "Toast should center on right secondary monitor");
    TEST_ASSERT(p.y == static_cast<int>(1440 * 0.25f), "Toast y should scale to right secondary monitor height");

    // 3. Left secondary monitor with negative X coordinates
    const RECT left_mon = { -1920, 0, 0, 1080 };
    p = ToastWindow::ComputePositionForMonitor(left_mon, 600, 80, 0.20f);
    TEST_ASSERT(p.x == -1920 + (1920 - 600) / 2, "Toast should center on left negative-X monitor");
    TEST_ASSERT(p.y == static_cast<int>(1080 * 0.20f), "Toast y should be computed on left monitor");

    // 4. Top secondary monitor with negative Y coordinates
    const RECT top_mon = { 0, -1080, 1920, 0 };
    p = ToastWindow::ComputePositionForMonitor(top_mon, 600, 80, 0.50f);
    TEST_ASSERT(p.x == 660, "Toast should center on top secondary monitor");
    TEST_ASSERT(p.y == -1080 + 540, "Toast y should offset from negative top monitor coordinate");

    // 5. Clamping inside monitor bounds (including negative coordinates)
    p = ToastWindow::ComputePositionForMonitor(left_mon, 600, 80, 0.0f);
    TEST_ASSERT(p.y == left_mon.top + 10, "Toast y should clamp to monitor top + 10");
    p = ToastWindow::ComputePositionForMonitor(left_mon, 600, 80, 1.0f);
    TEST_ASSERT(p.y == left_mon.bottom - 80 - 10, "Toast y should clamp to monitor bottom - height - 10");
    const RECT narrow_mon = { -500, 0, 0, 400 };
    p = ToastWindow::ComputePositionForMonitor(narrow_mon, 600, 80, 0.5f);
    TEST_ASSERT(p.x == narrow_mon.left + 10, "Wide toast should clamp to narrow monitor left + 10");

    // 6. MutatorAlertWindow multi-monitor positioning
    POINT mp = MutatorAlertWindow::ComputePositionForMonitor(left_mon, 250, 48, 0.20f, 0.70f);
    TEST_ASSERT(mp.x == -1920 + static_cast<int>(1920 * 0.20f) - 125,
                "Mutator toast x should map to left monitor");
    TEST_ASSERT(mp.y == static_cast<int>(1080 * 0.70f),
                "Mutator toast y should map to left monitor");
    mp = MutatorAlertWindow::ComputePositionForMonitor(right_mon, 250, 48, 1.0f, 0.70f);
    TEST_ASSERT(mp.x == right_mon.right - 250 - 10,
                "Mutator toast x should clamp to right monitor right edge");

    // 6.5 SettingsWindow multi-monitor centering and work-area height clamping
    RECT sr = SettingsWindow::ComputeWindowRectForMonitor(left_mon, 460, 720);
    TEST_ASSERT(sr.left == -1920 + (1920 - 460) / 2,
                "Settings window should center horizontally on left negative-X monitor");
    TEST_ASSERT(sr.top == (1080 - 720) / 2 && (sr.bottom - sr.top) == 720,
                "Settings window should center vertically on left monitor");
    const RECT short_mon = { 1920, 0, 3840, 720 };
    sr = SettingsWindow::ComputeWindowRectForMonitor(short_mon, 460, 900);
    TEST_ASSERT((sr.bottom - sr.top) == 700 && sr.top == 10 && sr.bottom == 710,
                "Settings window height should clamp inside target monitor work area");

    // 7. Live Win32 anchor tracking across available monitors
    std::vector<RECT> monitors;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR, HDC, LPRECT rc, LPARAM data) -> BOOL {
        auto* list = reinterpret_cast<std::vector<RECT>*>(data);
        list->push_back(*rc);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&monitors));

    if (!monitors.empty()) {
        HINSTANCE hInst = GetModuleHandleW(nullptr);
        HWND anchor = CreateWindowExW(0, L"STATIC", L"AnchorTest", WS_POPUP,
                                      monitors[0].left + 40, monitors[0].top + 40, 200, 200,
                                      nullptr, nullptr, hInst, nullptr);
        TEST_ASSERT(anchor != nullptr, "Anchor test window should be created");
        if (anchor) {
            auto& toast = ToastWindow::Instance();
            toast.Init(hInst, anchor);
            toast.ShowTestToast();
            HWND toast_hwnd = FindWindowW(L"SC2ToastOverlayNative", L"SC2 Toast Overlay");
            TEST_ASSERT(toast_hwnd != nullptr, "Toast overlay window should exist");
            if (toast_hwnd) {
                RECT tr{};
                GetWindowRect(toast_hwnd, &tr);
                TEST_ASSERT(tr.left >= monitors[0].left && tr.right <= monitors[0].right,
                            "Toast should appear on anchor window's initial monitor");
                if (monitors.size() >= 2) {
                    SetWindowPos(anchor, nullptr, monitors[1].left + 40, monitors[1].top + 40,
                                 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                    toast.OnAnchorMoved();
                    GetWindowRect(toast_hwnd, &tr);
                    TEST_ASSERT(tr.left >= monitors[1].left && tr.right <= monitors[1].right,
                                "Active toast should immediately follow anchor window to second monitor");
                }
            }
            toast.Hide();
            toast.Shutdown();
            DestroyWindow(anchor);
        }
    }
}

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "   SC2 Expo Native Verification Suite   " << std::endl;
    std::cout << "========================================" << std::endl;

    TestConfig();
    TestToastSounds();
    TestMapDetector();
    TestScheduleManager();
    TestTroopManager();
    TestMutatorManager();
    TestCommanderManager();
    TestTextureLoader();
    TestArtifactViewer();
    TestSc2Client();
    TestHotkeys();
    TestMultiMonitorToastPositioning();
    TestOverlayLifecycle();

    std::cout << "========================================" << std::endl;
    std::cout << "Results: " << g_tests_passed << "/" << g_tests_run << " tests passed." << std::endl;
    if (g_tests_passed == g_tests_run) {
        std::cout << "[SUCCESS] ALL TESTS PASSED!" << std::endl;
        return 0;
    } else {
        std::cout << "[FAILURE] SOME TESTS FAILED!" << std::endl;
        return 1;
    }
}
