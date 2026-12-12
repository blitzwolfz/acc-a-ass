#pragma once

#include <d3d12.h>
#include <dxgi1_4.h>
#include <imgui.h>

#include <filesystem>

namespace Kit::Renderer
{
    struct Texture
    {
        ImTextureID Id = ImTextureID_Invalid;
        int Width = 0;
        int Height = 0;
        ID3D12Resource* Resource = nullptr;
        int Slot = -1;
    };

    bool Initialize(HWND window, int width, int height);
    void Shutdown();

    void Resize(int width, int height);
    void BeginFrame();
    void EndFrame();

    Texture LoadTexture(const std::filesystem::path& path);
    void FreeTexture(Texture& texture);
}
