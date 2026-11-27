#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ToastSound {

struct Option {
    std::string id;
    std::filesystem::path path;
};

void Load(const std::filesystem::path& directory = L"resources/sound");
const std::vector<Option>& GetOptions();
const Option* GetOption(std::string_view id);
void Play(std::string_view id);

} // namespace ToastSound
