#include "texture_loader.h"
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>

static std::wstring Utf8ToWide(const std::string& path) {
    int length = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (length <= 0) return {};
    std::wstring wide(length, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wide.data(), length);
    wide.pop_back();
    return wide;
}

LayeredIcon LoadLayeredIcon(const std::string& path, int width, int height) {
    using Microsoft::WRL::ComPtr;
    const std::wstring wide_path = Utf8ToWide(path);
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICFormatConverter> converter;

    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateDecoderFromFilename(wide_path.c_str(), nullptr, GENERIC_READ,
                                                 WICDecodeMetadataCacheOnDemand, decoder.GetAddressOf())) ||
        FAILED(decoder->GetFrame(0, frame.GetAddressOf())) ||
        FAILED(factory->CreateBitmapScaler(scaler.GetAddressOf())) ||
        FAILED(scaler->Initialize(frame.Get(), width, height, WICBitmapInterpolationModeCubic)) ||
        FAILED(factory->CreateFormatConverter(converter.GetAddressOf())) ||
        FAILED(converter->Initialize(scaler.Get(), GUID_WICPixelFormat32bppPBGRA,
                                     WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        return {};
    }

    LayeredIcon icon{width, height, std::vector<uint32_t>(static_cast<size_t>(width) * height)};
    if (FAILED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(icon.pixels.size() * 4),
                                     reinterpret_cast<BYTE*>(icon.pixels.data())))) {
        return {};
    }
    return icon;
}

void LayeredIcon::BlendOnto(uint32_t* target, int target_width, int target_height, int x, int y) const {
    for (int iy = std::max(0, -y); iy < std::min(height, target_height - y); ++iy) {
        for (int ix = std::max(0, -x); ix < std::min(width, target_width - x); ++ix) {
            const uint32_t src = pixels[iy * width + ix];
            uint32_t& dst = target[(y + iy) * target_width + x + ix];
            const uint32_t inverse_alpha = 255 - (src >> 24);
            uint32_t result = 0;
            for (int shift = 0; shift <= 24; shift += 8) {
                const uint32_t source = (src >> shift) & 0xff;
                const uint32_t background = (dst >> shift) & 0xff;
                result |= (source + (background * inverse_alpha + 127) / 255) << shift;
            }
            dst = result;
        }
    }
}

TextureLoader& TextureLoader::Instance() {
    static TextureLoader instance;
    return instance;
}

bool TextureLoader::Init(ID3D11Device* device) {
    m_device = device;
    HRESULT hr = CoInitialize(NULL);
    return SUCCEEDED(hr) || hr == S_FALSE || hr == RPC_E_CHANGED_MODE;
}

void TextureLoader::Shutdown() {
    for (auto& kv : m_cache) {
        if (kv.second.srv) {
            kv.second.srv->Release();
        }
    }
    m_cache.clear();
    m_device = nullptr;
}

TextureData TextureLoader::LoadTexture(const std::string& filepath) {
    auto it = m_cache.find(filepath);
    if (it != m_cache.end()) {
        return it->second;
    }

    TextureData result = { nullptr, 0, 0 };
    if (!m_device) return result;

    // Convert UTF-8 path to wide string
    std::wstring wpath = Utf8ToWide(filepath);
    if (wpath.empty()) return result;

    IWICImagingFactory* pFactory = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                  IID_IWICImagingFactory, (LPVOID*)&pFactory);
    if (FAILED(hr)) return result;

    IWICBitmapDecoder* pDecoder = nullptr;
    hr = pFactory->CreateDecoderFromFilename(wpath.c_str(), NULL, GENERIC_READ,
                                            WICDecodeMetadataCacheOnDemand, &pDecoder);
    if (FAILED(hr)) {
        pFactory->Release();
        return result;
    }

    IWICBitmapFrameDecode* pFrame = nullptr;
    hr = pDecoder->GetFrame(0, &pFrame);
    if (FAILED(hr)) {
        pDecoder->Release();
        pFactory->Release();
        return result;
    }

    UINT width = 0, height = 0;
    pFrame->GetSize(&width, &height);

    IWICFormatConverter* pConverter = nullptr;
    hr = pFactory->CreateFormatConverter(&pConverter);
    if (FAILED(hr)) {
        pFrame->Release();
        pDecoder->Release();
        pFactory->Release();
        return result;
    }

    hr = pConverter->Initialize(pFrame, GUID_WICPixelFormat32bppRGBA,
                               WICBitmapDitherTypeNone, NULL, 0.0,
                               WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) {
        pConverter->Release();
        pFrame->Release();
        pDecoder->Release();
        pFactory->Release();
        return result;
    }

    std::vector<BYTE> buffer(width * height * 4);
    hr = pConverter->CopyPixels(NULL, width * 4, (UINT)buffer.size(), buffer.data());
    pConverter->Release();
    pFrame->Release();
    pDecoder->Release();
    pFactory->Release();

    if (FAILED(hr)) return result;

    // Create Direct3D 11 Texture2D
    D3D11_TEXTURE2D_DESC desc;
    ZeroMemory(&desc, sizeof(desc));
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;

    D3D11_SUBRESOURCE_DATA subResource;
    subResource.pSysMem = buffer.data();
    subResource.SysMemPitch = desc.Width * 4;
    subResource.SysMemSlicePitch = 0;

    ID3D11Texture2D* pTexture = nullptr;
    hr = m_device->CreateTexture2D(&desc, &subResource, &pTexture);
    if (FAILED(hr)) return result;

    // Create Shader Resource View
    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc;
    ZeroMemory(&srvDesc, sizeof(srvDesc));
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = desc.MipLevels;
    srvDesc.Texture2D.MostDetailedMip = 0;

    hr = m_device->CreateShaderResourceView(pTexture, &srvDesc, &result.srv);
    pTexture->Release();

    if (SUCCEEDED(hr)) {
        result.width = (int)width;
        result.height = (int)height;
        m_cache[filepath] = result;
    }
    return result;
}

void TextureLoader::ReleaseTexture(const std::string& filepath) {
    auto it = m_cache.find(filepath);
    if (it != m_cache.end()) {
        if (it->second.srv) {
            it->second.srv->Release();
        }
        m_cache.erase(it);
    }
}
