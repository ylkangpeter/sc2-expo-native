#pragma once

#include <d3d11.h>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct LayeredIcon {
    int width = 0;
    int height = 0;
    std::vector<uint32_t> pixels; // Premultiplied BGRA

    void BlendOnto(uint32_t* target, int target_width, int target_height, int x, int y) const;
};

LayeredIcon LoadLayeredIcon(const std::string& path, int width, int height);

struct TextureData {
    ID3D11ShaderResourceView* srv = nullptr;
    int width = 0;
    int height = 0;
};

class TextureLoader {
public:
    static TextureLoader& Instance();

    bool Init(ID3D11Device* device);
    void Shutdown();

    // Loads image from file (PNG, WebP, JPG, BMP) and caches it.
    TextureData LoadTexture(const std::string& filepath);
    void ReleaseTexture(const std::string& filepath);

private:
    TextureLoader() = default;
    ID3D11Device* m_device = nullptr;
    std::unordered_map<std::string, TextureData> m_cache;
};
