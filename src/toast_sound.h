#pragma once

#include <array>
#include <string_view>
#include "../res/toast_sound_ids.h"

namespace ToastSound {

struct Option {
    const char* id;
    const char* label;
    int resource_id;
};

inline constexpr std::array options = {
    Option{"correct-answer", "Correct Answer GameShow", IDW_CORRECT_ANSWER},
    Option{"gta-v-notification", "GTA V Notification", IDW_GTA_V_NOTIFICATION},
    Option{"asian-meme-huh", "Asian Meme Huh?", IDW_ASIAN_MEME_HUH},
    Option{"buzzer", "Buzzer", IDW_BUZZER},
    Option{"gunshot-meme", "Gunshot Meme", IDW_GUNSHOT_MEME},
    Option{"metal-gear-alert", "Metal Gear Alert", IDW_METAL_GEAR_ALERT},
    Option{"enemy-spotted", "Enemy Spotted", IDW_ENEMY_SPOTTED},
};

inline const Option& GetOption(std::string_view id) {
    for (const auto& option : options) {
        if (id == option.id) return option;
    }
    return options.front();
}

void Play(std::string_view id);

} // namespace ToastSound
