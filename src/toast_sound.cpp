#include "toast_sound.h"
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>

namespace ToastSound {
namespace {
std::vector<Option> options;
}

void Load(const std::filesystem::path& directory) {
    namespace fs = std::filesystem;
    options.clear();
    std::error_code error;
    const fs::path absolute_dir = fs::absolute(directory, error);
    if (error) return;

    const fs::directory_iterator end;
    for (fs::directory_iterator file(absolute_dir, error); !error && file != end; file.increment(error)) {
        const auto& path = file->path();
        if (CompareStringOrdinal(path.extension().c_str(), -1, L".wav", -1, TRUE) != CSTR_EQUAL) continue;
        std::error_code file_error;
        if (!file->is_regular_file(file_error)) continue;
        const auto name = path.stem().u8string();
        options.push_back({std::string(name.begin(), name.end()), path});
    }
    std::ranges::sort(options, {}, &Option::id);
}

const std::vector<Option>& GetOptions() {
    return options;
}

const Option* GetOption(std::string_view id) {
    const auto selected = std::ranges::find(options, id, &Option::id);
    if (selected != options.end()) return &*selected;
    return options.empty() ? nullptr : &options.front();
}

void Play(std::string_view id) {
    if (const auto* option = GetOption(id)) {
        PlaySoundW(option->path.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    }
}

} // namespace ToastSound
