#include "toast_sound.h"
#include <windows.h>
#include <mmsystem.h>

void ToastSound::Play(std::string_view id) {
    PlaySoundW(MAKEINTRESOURCEW(GetOption(id).resource_id), GetModuleHandleW(nullptr),
               SND_RESOURCE | SND_ASYNC | SND_NODEFAULT);
}
