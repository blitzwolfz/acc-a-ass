#include "Renderer.h"

#include <imgui_impl_dx12.h>
#include <imgui_impl_win32.h>

#include <wincodec.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace Kit::Renderer
{
    static constexpr UINT BufferCount = 3;
    static constexpr UINT SrvCount = 64;
    static constexpr DXGI_FORMAT Format = DXGI_FORMAT_R8G8B8A8_UNORM;

    static ID3D12Device* s_Device = nullptr;
    static ID3D12CommandQueue* s_Queue = nullptr;
    static IDXGISwapChain3* s_SwapChain = nullptr;
    static ID3D12DescriptorHeap* s_RtvHeap = nullptr;
    static ID3D12DescriptorHeap* s_SrvHeap = nullptr;
    static UINT s_RtvSize = 0;
    static UINT s_SrvSize = 0;
    static bool s_SrvUsed[SrvCount] = {};
    static ID3D12Resource* s_Buffers[BufferCount] = {};
    static D3D12_CPU_DESCRIPTOR_HANDLE s_Rtvs[BufferCount] = {};
    static ID3D12CommandAllocator* s_Allocators[BufferCount] = {};
    static UINT64 s_FrameFence[BufferCount] = {};
    static ID3D12GraphicsCommandList* s_List = nullptr;
    static ID3D12Fence* s_Fence = nullptr;
    static HANDLE s_FenceEvent = nullptr;
    static UINT64 s_FenceValue = 0;

    template <typename T>
    static void Release(T*& object)
    {
        if (object)
            object->Release();
        object = nullptr;
    }

    static int AllocSlot()
    {
        for (UINT i = 0; i < SrvCount; ++i)
        {
            if (!s_SrvUsed[i])
            {
                s_SrvUsed[i] = true;
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    static D3D12_CPU_DESCRIPTOR_HANDLE SlotCpu(int slot)
    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle = s_SrvHeap->GetCPUDescriptorHandleForHeapStart();
        handle.ptr += static_cast<SIZE_T>(slot) * s_SrvSize;
        return handle;
    }

    static D3D12_GPU_DESCRIPTOR_HANDLE SlotGpu(int slot)
    {
        D3D12_GPU_DESCRIPTOR_HANDLE handle = s_SrvHeap->GetGPUDescriptorHandleForHeapStart();
        handle.ptr += static_cast<UINT64>(slot) * s_SrvSize;
        return handle;
    }

    static void WaitIdle()
    {
        if (!s_Queue || !s_Fence)
            return;
        const UINT64 value = ++s_FenceValue;
        s_Queue->Signal(s_Fence, value);
        if (s_Fence->GetCompletedValue() < value)
        {
            s_Fence->SetEventOnCompletion(value, s_FenceEvent);
            WaitForSingleObject(s_FenceEvent, INFINITE);
        }
    }

    static bool CreateTargets()
    {
        for (UINT i = 0; i < BufferCount; ++i)
        {
            if (FAILED(s_SwapChain->GetBuffer(i, IID_PPV_ARGS(&s_Buffers[i]))))
                return false;
            s_Rtvs[i] = s_RtvHeap->GetCPUDescriptorHandleForHeapStart();
            s_Rtvs[i].ptr += static_cast<SIZE_T>(i) * s_RtvSize;
            s_Device->CreateRenderTargetView(s_Buffers[i], nullptr, s_Rtvs[i]);
        }
        return true;
    }

    bool Initialize(HWND window, int width, int height)
    {
        if (FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&s_Device))))
            return false;

        D3D12_COMMAND_QUEUE_DESC queueDesc = {};
        queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        if (FAILED(s_Device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&s_Queue))))
            return false;

        IDXGIFactory4* factory = nullptr;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
            return false;
        DXGI_SWAP_CHAIN_DESC1 swapDesc = {};
        swapDesc.Width = static_cast<UINT>(width);
        swapDesc.Height = static_cast<UINT>(height);
        swapDesc.Format = Format;
        swapDesc.SampleDesc.Count = 1;
        swapDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swapDesc.BufferCount = BufferCount;
        swapDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        IDXGISwapChain1* swapChain1 = nullptr;
        const HRESULT created = factory->CreateSwapChainForHwnd(s_Queue, window, &swapDesc, nullptr, nullptr, &swapChain1);
        factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);
        factory->Release();
        if (FAILED(created) || FAILED(swapChain1->QueryInterface(IID_PPV_ARGS(&s_SwapChain))))
            return false;
        swapChain1->Release();

        D3D12_DESCRIPTOR_HEAP_DESC rtvDesc = {};
        rtvDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        rtvDesc.NumDescriptors = BufferCount;
        if (FAILED(s_Device->CreateDescriptorHeap(&rtvDesc, IID_PPV_ARGS(&s_RtvHeap))))
            return false;
        s_RtvSize = s_Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

        D3D12_DESCRIPTOR_HEAP_DESC srvDesc = {};
        srvDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        srvDesc.NumDescriptors = SrvCount;
        srvDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        if (FAILED(s_Device->CreateDescriptorHeap(&srvDesc, IID_PPV_ARGS(&s_SrvHeap))))
            return false;
        s_SrvSize = s_Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

        for (UINT i = 0; i < BufferCount; ++i)
            if (FAILED(s_Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&s_Allocators[i]))))
                return false;
        if (FAILED(s_Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, s_Allocators[0], nullptr, IID_PPV_ARGS(&s_List))))
            return false;
        s_List->Close();
        if (FAILED(s_Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&s_Fence))))
            return false;
        s_FenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!CreateTargets())
            return false;

        // The kit's own ImGui; the mod has a separate copy inside the .asi.
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = "UITestKit.imgui.ini";
        io.LogFilename = nullptr;
        ImGui::StyleColorsDark();
        ImGuiStyle& style = ImGui::GetStyle();
        style.WindowRounding = 8.f;
        style.FrameRounding = 5.f;
        style.GrabRounding = 5.f;
        style.WindowBorderSize = 1.f;
        style.Colors[ImGuiCol_WindowBg].w = 0.94f;

        ImGui_ImplWin32_Init(window);
        ImGui_ImplDX12_InitInfo info;
        info.Device = s_Device;
        info.CommandQueue = s_Queue;
        info.NumFramesInFlight = BufferCount;
        info.RTVFormat = Format;
        info.SrvDescriptorHeap = s_SrvHeap;
        info.SrvDescriptorAllocFn = [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* cpu, D3D12_GPU_DESCRIPTOR_HANDLE* gpu) {
            const int slot = AllocSlot();
            *cpu = SlotCpu(slot < 0 ? 0 : slot);
            *gpu = SlotGpu(slot < 0 ? 0 : slot);
        };
        info.SrvDescriptorFreeFn = [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE cpu, D3D12_GPU_DESCRIPTOR_HANDLE) {
            const int slot = static_cast<int>((cpu.ptr - s_SrvHeap->GetCPUDescriptorHandleForHeapStart().ptr) / s_SrvSize);
            if (slot >= 0 && slot < static_cast<int>(SrvCount))
                s_SrvUsed[slot] = false;
        };
        return ImGui_ImplDX12_Init(&info);
    }

    void Shutdown()
    {
        WaitIdle();
        ImGui_ImplDX12_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        for (UINT i = 0; i < BufferCount; ++i)
        {
            Release(s_Buffers[i]);
            Release(s_Allocators[i]);
        }
        Release(s_List);
        Release(s_Fence);
        Release(s_RtvHeap);
        Release(s_SrvHeap);
        Release(s_SwapChain);
        Release(s_Queue);
        Release(s_Device);
        if (s_FenceEvent)
            CloseHandle(s_FenceEvent);
        s_FenceEvent = nullptr;
    }

    void Resize(int width, int height)
    {
        if (!s_SwapChain || width <= 0 || height <= 0)
            return;
        WaitIdle();
        for (ID3D12Resource*& buffer : s_Buffers)
            Release(buffer);
        s_SwapChain->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height), DXGI_FORMAT_UNKNOWN, 0);
        CreateTargets();
    }

    void BeginFrame()
    {
        ImGui_ImplDX12_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
    }

    void EndFrame()
    {
        ImGui::Render();

        const UINT index = s_SwapChain->GetCurrentBackBufferIndex();
        if (s_Fence->GetCompletedValue() < s_FrameFence[index])
        {
            s_Fence->SetEventOnCompletion(s_FrameFence[index], s_FenceEvent);
            WaitForSingleObject(s_FenceEvent, INFINITE);
        }
        s_Allocators[index]->Reset();
        s_List->Reset(s_Allocators[index], nullptr);

        D3D12_RESOURCE_BARRIER barrier = {};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition.pResource = s_Buffers[index];
        barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
        barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        s_List->ResourceBarrier(1, &barrier);

        const float clear[4] = { 0.f, 0.f, 0.f, 1.f };
        s_List->ClearRenderTargetView(s_Rtvs[index], clear, 0, nullptr);
        s_List->OMSetRenderTargets(1, &s_Rtvs[index], FALSE, nullptr);
        s_List->SetDescriptorHeaps(1, &s_SrvHeap);
        ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), s_List);

        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
        s_List->ResourceBarrier(1, &barrier);
        s_List->Close();

        ID3D12CommandList* lists[] = { s_List };
        s_Queue->ExecuteCommandLists(1, lists);
        s_SwapChain->Present(1, 0); // the mod draws its overlay in here
        s_FrameFence[index] = ++s_FenceValue;
        s_Queue->Signal(s_Fence, s_FrameFence[index]);
    }

    static bool Decode(const std::filesystem::path& path, std::vector<unsigned char>& pixels, UINT& width, UINT& height)
    {
        IWICImagingFactory* factory = nullptr;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))))
            return false;
        bool ok = false;
        IWICBitmapDecoder* decoder = nullptr;
        IWICBitmapFrameDecode* frame = nullptr;
        IWICFormatConverter* converter = nullptr;
        if (SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) &&
            SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
            SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)) &&
            SUCCEEDED(converter->GetSize(&width, &height)) && width > 0 && height > 0 && width <= 16384 && height <= 16384)
        {
            pixels.resize(static_cast<size_t>(width) * height * 4);
            ok = SUCCEEDED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data()));
        }
        Release(converter);
        Release(frame);
        Release(decoder);
        Release(factory);
        return ok;
    }

    Texture LoadTexture(const std::filesystem::path& path)
    {
        Texture texture;
        std::vector<unsigned char> pixels;
        UINT width = 0;
        UINT height = 0;
        if (!Decode(path, pixels, width, height))
            return texture;
        const int slot = AllocSlot();
        if (slot < 0)
            return texture;

        D3D12_HEAP_PROPERTIES defaultHeap = {};
        defaultHeap.Type = D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC desc = {};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        desc.Width = width;
        desc.Height = height;
        desc.DepthOrArraySize = 1;
        desc.MipLevels = 1;
        desc.Format = Format;
        desc.SampleDesc.Count = 1;
        ID3D12Resource* resource = nullptr;
        if (FAILED(s_Device->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                IID_PPV_ARGS(&resource))))
        {
            s_SrvUsed[slot] = false;
            return texture;
        }

        // Rows padded to 256 bytes in the upload buffer.
        const UINT pitch = (width * 4 + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) & ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1);
        D3D12_HEAP_PROPERTIES uploadHeap = {};
        uploadHeap.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC bufferDesc = {};
        bufferDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        bufferDesc.Width = static_cast<UINT64>(pitch) * height;
        bufferDesc.Height = 1;
        bufferDesc.DepthOrArraySize = 1;
        bufferDesc.MipLevels = 1;
        bufferDesc.SampleDesc.Count = 1;
        bufferDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        ID3D12Resource* upload = nullptr;
        if (FAILED(s_Device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &bufferDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                IID_PPV_ARGS(&upload))))
        {
            Release(resource);
            s_SrvUsed[slot] = false;
            return texture;
        }
        unsigned char* mapped = nullptr;
        upload->Map(0, nullptr, reinterpret_cast<void**>(&mapped));
        for (UINT y = 0; y < height; ++y)
            std::memcpy(mapped + static_cast<size_t>(y) * pitch, pixels.data() + static_cast<size_t>(y) * width * 4, width * 4);
        upload->Unmap(0, nullptr);

        ID3D12CommandAllocator* allocator = nullptr;
        ID3D12GraphicsCommandList* list = nullptr;
        s_Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator));
        s_Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator, nullptr, IID_PPV_ARGS(&list));

        D3D12_TEXTURE_COPY_LOCATION source = {};
        source.pResource = upload;
        source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        source.PlacedFootprint.Footprint.Format = Format;
        source.PlacedFootprint.Footprint.Width = width;
        source.PlacedFootprint.Footprint.Height = height;
        source.PlacedFootprint.Footprint.Depth = 1;
        source.PlacedFootprint.Footprint.RowPitch = pitch;
        D3D12_TEXTURE_COPY_LOCATION target = {};
        target.pResource = resource;
        target.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        list->CopyTextureRegion(&target, 0, 0, 0, &source, nullptr);

        D3D12_RESOURCE_BARRIER barrier = {};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition.pResource = resource;
        barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        list->ResourceBarrier(1, &barrier);
        list->Close();
        ID3D12CommandList* lists[] = { list };
        s_Queue->ExecuteCommandLists(1, lists);
        WaitIdle();
        Release(list);
        Release(allocator);
        Release(upload);

        D3D12_SHADER_RESOURCE_VIEW_DESC view = {};
        view.Format = Format;
        view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        view.Texture2D.MipLevels = 1;
        s_Device->CreateShaderResourceView(resource, &view, SlotCpu(slot));

        texture.Id = static_cast<ImTextureID>(SlotGpu(slot).ptr);
        texture.Width = static_cast<int>(width);
        texture.Height = static_cast<int>(height);
        texture.Resource = resource;
        texture.Slot = slot;
        return texture;
    }

    void FreeTexture(Texture& texture)
    {
        if (!texture.Resource)
            return;
        WaitIdle();
        Release(texture.Resource);
        if (texture.Slot >= 0)
            s_SrvUsed[texture.Slot] = false;
        texture = {};
    }
}
