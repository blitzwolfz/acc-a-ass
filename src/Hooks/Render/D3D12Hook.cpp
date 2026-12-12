#include "Common.hpp"

#include "Hooks/Render/D3D12Hook.hpp"

#include "Hooks/Render/RenderDiagnostics.hpp"
#include "UI/Render.h"
#include "Utils/Keys/Keys.hpp"
#include "Utils/Logger/Logger.hpp"

#include <MinHook.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <imgui.h>
#include <imgui_impl_dx12.h>
#include <imgui_impl_win32.h>

namespace D3D12Hook {

	using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*, UINT, UINT);
	using Present1Fn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);
	using ResizeBuffersFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*, UINT, UINT, UINT, DXGI_FORMAT, UINT);
	using ResizeBuffers1Fn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*, UINT, UINT, UINT, DXGI_FORMAT, UINT, const UINT*,
		IUnknown* const*);
	using ExecuteCommandListsFn = void(STDMETHODCALLTYPE*)(ID3D12CommandQueue*, UINT, ID3D12CommandList* const*);
	using D3D12CreateDeviceFn = HRESULT(WINAPI*)(IUnknown*, D3D_FEATURE_LEVEL, REFIID, void**);
	using CreateDXGIFactory1Fn = HRESULT(WINAPI*)(REFIID, void**);

	// vtable slots, base interfaces included (IUnknown 0-2, IDXGIObject 3-6, ...)
	static constexpr size_t kPresentSlot = 8;
	static constexpr size_t kResizeBuffersSlot = 13;
	static constexpr size_t kPresent1Slot = 22;
	static constexpr size_t kResizeBuffers1Slot = 39;
	static constexpr size_t kExecuteCommandListsSlot = 10;

	static constexpr UINT kSrvDescriptorCount = 64;

	static PresentFn original_present = nullptr;
	static Present1Fn original_present1 = nullptr;
	static ResizeBuffersFn original_resize_buffers = nullptr;
	static ResizeBuffers1Fn original_resize_buffers1 = nullptr;
	static ExecuteCommandListsFn original_execute_command_lists = nullptr;

	static PresentFn vt_present = nullptr;
	static Present1Fn vt_present1 = nullptr;
	static ResizeBuffersFn vt_resize_buffers = nullptr;
	static ResizeBuffers1Fn vt_resize_buffers1 = nullptr;
	static ExecuteCommandListsFn vt_execute_command_lists = nullptr;

	struct SlotPatch {
		void** slot;
		void* previous;
		void* detour;
		const char* name;
	};
	static std::vector<SlotPatch> slot_patches;
	static void** swap_chain_vtable = nullptr;
	static void** queue_vtable = nullptr;

	static std::vector<void*> hooked_targets;
	static std::atomic<ID3D12CommandQueue*> game_queue{nullptr};
	static std::atomic<uint64_t> frames_presented{0};
	static std::atomic<uint64_t> game_work{0};
	static std::atomic<bool> installed{false};
	static std::atomic<bool> overlay_running{false};
	static std::atomic<bool> overlay_failed{false};

	static uint8_t* present_target = nullptr;
	static uint8_t present_patch[5] = {};

	// A call can pass through several of our hooks: only the outermost does the work.
	static thread_local int present_depth = 0;
	static thread_local int execute_depth = 0;

	static std::atomic<int> calls_in_flight{0};
	struct InFlight {
		InFlight() { calls_in_flight.fetch_add(1); }
		~InFlight() { calls_in_flight.fetch_sub(1); }
		InFlight(const InFlight&) = delete;
		InFlight& operator=(const InFlight&) = delete;
	};

	template <typename T>
	static void SafeRelease(T*& object)
	{
		if (object)
		{
			object->Release();
			object = nullptr;
		}
	}

	struct SrvAllocator {
		ID3D12DescriptorHeap* heap = nullptr;
		D3D12_CPU_DESCRIPTOR_HANDLE cpu_start{};
		D3D12_GPU_DESCRIPTOR_HANDLE gpu_start{};
		UINT increment = 0;
		std::vector<UINT> free_slots;

		bool Create(ID3D12Device* device, UINT count)
		{
			D3D12_DESCRIPTOR_HEAP_DESC desc{};
			desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
			desc.NumDescriptors = count;
			desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
			if (FAILED(device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&heap))))
				return false;
			cpu_start = heap->GetCPUDescriptorHandleForHeapStart();
			gpu_start = heap->GetGPUDescriptorHandleForHeapStart();
			increment = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
			free_slots.clear();
			for (UINT i = count; i > 0; --i)
				free_slots.push_back(i - 1);
			return true;
		}

		void Alloc(D3D12_CPU_DESCRIPTOR_HANDLE* cpu, D3D12_GPU_DESCRIPTOR_HANDLE* gpu)
		{
			IM_ASSERT(!free_slots.empty() && "out of SRV descriptors");
			const UINT slot = free_slots.back();
			free_slots.pop_back();
			cpu->ptr = cpu_start.ptr + static_cast<SIZE_T>(slot) * increment;
			gpu->ptr = gpu_start.ptr + static_cast<UINT64>(slot) * increment;
		}

		void Free(D3D12_CPU_DESCRIPTOR_HANDLE cpu, D3D12_GPU_DESCRIPTOR_HANDLE)
		{
			free_slots.push_back(static_cast<UINT>((cpu.ptr - cpu_start.ptr) / increment));
		}

		void Destroy()
		{
			SafeRelease(heap);
			free_slots.clear();
		}
	};

	struct FrameContext {
		ID3D12CommandAllocator* allocator = nullptr;
		ID3D12Resource* back_buffer = nullptr;
		D3D12_CPU_DESCRIPTOR_HANDLE rtv{};
		UINT64 fence_value = 0;
	};

	struct Renderer {
		ID3D12Device* device = nullptr;
		IDXGISwapChain3* swap_chain = nullptr; // identity only, not owned
		ID3D12CommandQueue* checked_queue = nullptr;
		SrvAllocator srv;
		ID3D12DescriptorHeap* rtv_heap = nullptr;
		ID3D12GraphicsCommandList* command_list = nullptr;
		ID3D12Fence* fence = nullptr;
		HANDLE fence_event = nullptr;
		UINT64 fence_counter = 0;
		std::vector<FrameContext> frames;
		DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
		DXGI_FORMAT backend_format = DXGI_FORMAT_UNKNOWN;
		HWND window = nullptr;
		bool overlay_ready = false;
		bool backend_ready = false;
		bool failed = false;
	};

	static Renderer r;
	static std::mutex render_mutex;

	static void WaitForFence(UINT64 value)
	{
		if (!r.fence || value == 0 || r.fence->GetCompletedValue() >= value)
			return;
		if (SUCCEEDED(r.fence->SetEventOnCompletion(value, r.fence_event)))
			WaitForSingleObject(r.fence_event, 2000);
	}

	static void ReleaseFrames()
	{
		WaitForFence(r.fence_counter);
		for (FrameContext& frame : r.frames)
		{
			SafeRelease(frame.back_buffer);
			SafeRelease(frame.allocator);
		}
		r.frames.clear();
		SafeRelease(r.command_list);
		SafeRelease(r.rtv_heap);
	}

	static void ShutdownBackend()
	{
		if (r.backend_ready)
		{
			WaitForFence(r.fence_counter);
			ImGui_ImplDX12_Shutdown();
			r.backend_ready = false;
			overlay_running = false;
		}
	}

	static void ReleaseDevice()
	{
		ShutdownBackend();
		ReleaseFrames();
		r.srv.Destroy();
		SafeRelease(r.fence);
		if (r.fence_event)
		{
			CloseHandle(r.fence_event);
			r.fence_event = nullptr;
		}
		SafeRelease(r.device);
		r.fence_counter = 0;
		r.checked_queue = nullptr;
	}

	static bool CreateDeviceObjects(IDXGISwapChain3* swap_chain)
	{
		if (FAILED(swap_chain->GetDevice(IID_PPV_ARGS(&r.device))))
			return false;
		if (!r.srv.Create(r.device, kSrvDescriptorCount))
			return false;
		if (FAILED(r.device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&r.fence))))
			return false;
		r.fence_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
		return r.fence_event != nullptr;
	}

	static bool CreateFrames(IDXGISwapChain3* swap_chain)
	{
		DXGI_SWAP_CHAIN_DESC desc{};
		if (FAILED(swap_chain->GetDesc(&desc)) || desc.BufferCount == 0)
			return false;
		r.format = desc.BufferDesc.Format;
		r.window = desc.OutputWindow;

		D3D12_DESCRIPTOR_HEAP_DESC heap_desc{};
		heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
		heap_desc.NumDescriptors = desc.BufferCount;
		if (FAILED(r.device->CreateDescriptorHeap(&heap_desc, IID_PPV_ARGS(&r.rtv_heap))))
			return false;

		const UINT rtv_size = r.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
		D3D12_CPU_DESCRIPTOR_HANDLE rtv = r.rtv_heap->GetCPUDescriptorHandleForHeapStart();
		r.frames.resize(desc.BufferCount);
		for (UINT i = 0; i < desc.BufferCount; ++i)
		{
			FrameContext& frame = r.frames[i];
			if (FAILED(swap_chain->GetBuffer(i, IID_PPV_ARGS(&frame.back_buffer))))
				return false;
			if (FAILED(r.device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&frame.allocator))))
				return false;
			frame.rtv = rtv;
			r.device->CreateRenderTargetView(frame.back_buffer, nullptr, rtv);
			rtv.ptr += rtv_size;
		}

		if (FAILED(r.device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, r.frames[0].allocator, nullptr,
				IID_PPV_ARGS(&r.command_list))))
			return false;
		r.command_list->Close();
		return true;
	}

	static bool InitBackend(ID3D12CommandQueue* queue)
	{
		ImGui_ImplDX12_InitInfo info;
		info.Device = r.device;
		info.CommandQueue = queue;
		info.NumFramesInFlight = static_cast<int>(r.frames.size());
		info.RTVFormat = r.format;
		info.DSVFormat = DXGI_FORMAT_UNKNOWN;
		info.SrvDescriptorHeap = r.srv.heap;
		info.SrvDescriptorAllocFn = [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* cpu,
										D3D12_GPU_DESCRIPTOR_HANDLE* gpu) { r.srv.Alloc(cpu, gpu); };
		info.SrvDescriptorFreeFn = [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE cpu,
									   D3D12_GPU_DESCRIPTOR_HANDLE gpu) { r.srv.Free(cpu, gpu); };
		if (!ImGui_ImplDX12_Init(&info))
			return false;
		r.backend_ready = true;
		r.backend_format = r.format;
		return true;
	}

	// The captured queue must belong to the swap chain's device.
	static bool QueueMatchesDevice(ID3D12CommandQueue* queue)
	{
		if (queue == r.checked_queue)
			return true;
		ID3D12Device* queue_device = nullptr;
		const bool same = SUCCEEDED(queue->GetDevice(IID_PPV_ARGS(&queue_device))) && queue_device == r.device;
		SafeRelease(queue_device);
		if (!same)
		{
			game_queue.compare_exchange_strong(queue, nullptr);
			return false;
		}
		r.checked_queue = queue;
		return true;
	}

	static void Fail(const char* what)
	{
		Log::Error("Overlay disabled: {}", what);
		r.failed = true;
		overlay_failed = true;
	}

	static void RenderOverlay(IDXGISwapChain3* swap_chain)
	{
		std::lock_guard lock(render_mutex);
		if (r.failed)
			return;
		ID3D12CommandQueue* queue = game_queue.load();
		if (!queue)
			return;

		if (r.swap_chain != swap_chain)
		{
			ID3D12Device* device = nullptr;
			const bool same_device = r.device && SUCCEEDED(swap_chain->GetDevice(IID_PPV_ARGS(&device))) && device == r.device;
			SafeRelease(device);
			if (same_device)
				ReleaseFrames();
			else
				ReleaseDevice();
			r.swap_chain = swap_chain;
		}

		if (!r.device && !CreateDeviceObjects(swap_chain))
			return Fail("could not create D3D12 device objects");
		if (!QueueMatchesDevice(queue))
			return;
		if (r.frames.empty() && !CreateFrames(swap_chain))
			return Fail("could not get the swap chain buffers");

		if (!r.overlay_ready)
		{
			if (!UI::Initialize(r.window))
				return Fail("ImGui setup failed");
			r.overlay_ready = true;
		}
		if (r.backend_ready && r.backend_format != r.format)
			ShutdownBackend();
		if (!r.backend_ready)
		{
			if (!InitBackend(queue))
				return Fail("ImGui DX12 backend failed to start");
			Log::Info("Overlay running (DirectX 12, {} back buffers, format {})", r.frames.size(), static_cast<int>(r.format));
			overlay_running = true;
		}

		const UINT index = swap_chain->GetCurrentBackBufferIndex();
		if (index >= r.frames.size())
			return;
		FrameContext& frame = r.frames[index];
		WaitForFence(frame.fence_value);

		ImGui_ImplDX12_NewFrame();
		ImGui_ImplWin32_NewFrame();
		Keys::FeedImGui();
		ImGui::NewFrame();
		UI::Render();
		ImGui::Render();

		frame.allocator->Reset();
		r.command_list->Reset(frame.allocator, nullptr);

		D3D12_RESOURCE_BARRIER barrier{};
		barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
		barrier.Transition.pResource = frame.back_buffer;
		barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
		barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
		barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
		r.command_list->ResourceBarrier(1, &barrier);

		r.command_list->OMSetRenderTargets(1, &frame.rtv, FALSE, nullptr);
		ID3D12DescriptorHeap* heaps[] = {r.srv.heap};
		r.command_list->SetDescriptorHeaps(1, heaps);
		ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), r.command_list);

		barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
		barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
		r.command_list->ResourceBarrier(1, &barrier);
		r.command_list->Close();

		ID3D12CommandList* lists[] = {r.command_list};
		original_execute_command_lists(queue, 1, lists);
		queue->Signal(r.fence, ++r.fence_counter);
		frame.fence_value = r.fence_counter;
	}

	static HRESULT PresentChain(PresentFn next, IDXGISwapChain3* swap_chain, UINT sync_interval, UINT flags)
	{
		InFlight in_flight;
		if (present_depth++ == 0 && !(flags & DXGI_PRESENT_TEST))
		{
			frames_presented.fetch_add(1, std::memory_order_relaxed);
			RenderOverlay(swap_chain);
		}
		const HRESULT result = next(swap_chain, sync_interval, flags);
		--present_depth;
		return result;
	}

	static HRESULT Present1Chain(Present1Fn next, IDXGISwapChain3* swap_chain, UINT sync_interval, UINT flags,
		const DXGI_PRESENT_PARAMETERS* parameters)
	{
		InFlight in_flight;
		if (present_depth++ == 0 && !(flags & DXGI_PRESENT_TEST))
		{
			frames_presented.fetch_add(1, std::memory_order_relaxed);
			RenderOverlay(swap_chain);
		}
		const HRESULT result = next(swap_chain, sync_interval, flags, parameters);
		--present_depth;
		return result;
	}

	// ResizeBuffers fails while we still hold back buffer references.
	static void DropFramesForResize()
	{
		std::lock_guard lock(render_mutex);
		ReleaseFrames();
	}

	static void ExecuteChain(ExecuteCommandListsFn next, ID3D12CommandQueue* queue, UINT count, ID3D12CommandList* const* lists)
	{
		InFlight in_flight;
		if (execute_depth++ == 0)
		{
			game_work.fetch_add(1, std::memory_order_relaxed);
			if (!game_queue.load(std::memory_order_relaxed) && queue->GetDesc().Type == D3D12_COMMAND_LIST_TYPE_DIRECT)
			{
				ID3D12CommandQueue* expected = nullptr;
				game_queue.compare_exchange_strong(expected, queue);
			}
		}
		next(queue, count, lists);
		--execute_depth;
	}

	static HRESULT STDMETHODCALLTYPE HookPresent(IDXGISwapChain3* swap_chain, UINT sync_interval, UINT flags)
	{
		return PresentChain(original_present, swap_chain, sync_interval, flags);
	}

	static HRESULT STDMETHODCALLTYPE HookPresent1(IDXGISwapChain3* swap_chain, UINT sync_interval, UINT flags,
		const DXGI_PRESENT_PARAMETERS* parameters)
	{
		return Present1Chain(original_present1, swap_chain, sync_interval, flags, parameters);
	}

	static HRESULT STDMETHODCALLTYPE HookResizeBuffers(IDXGISwapChain3* swap_chain, UINT count, UINT width, UINT height,
		DXGI_FORMAT format, UINT flags)
	{
		InFlight in_flight;
		DropFramesForResize();
		return original_resize_buffers(swap_chain, count, width, height, format, flags);
	}

	static HRESULT STDMETHODCALLTYPE HookResizeBuffers1(IDXGISwapChain3* swap_chain, UINT count, UINT width, UINT height,
		DXGI_FORMAT format, UINT flags, const UINT* node_masks, IUnknown* const* queues)
	{
		InFlight in_flight;
		DropFramesForResize();
		return original_resize_buffers1(swap_chain, count, width, height, format, flags, node_masks, queues);
	}

	static void STDMETHODCALLTYPE HookExecuteCommandLists(ID3D12CommandQueue* queue, UINT count, ID3D12CommandList* const* lists)
	{
		ExecuteChain(original_execute_command_lists, queue, count, lists);
	}

	static HRESULT STDMETHODCALLTYPE VtPresent(IDXGISwapChain3* swap_chain, UINT sync_interval, UINT flags)
	{
		return PresentChain(vt_present, swap_chain, sync_interval, flags);
	}

	static HRESULT STDMETHODCALLTYPE VtPresent1(IDXGISwapChain3* swap_chain, UINT sync_interval, UINT flags,
		const DXGI_PRESENT_PARAMETERS* parameters)
	{
		return Present1Chain(vt_present1, swap_chain, sync_interval, flags, parameters);
	}

	static HRESULT STDMETHODCALLTYPE VtResizeBuffers(IDXGISwapChain3* swap_chain, UINT count, UINT width, UINT height,
		DXGI_FORMAT format, UINT flags)
	{
		InFlight in_flight;
		DropFramesForResize();
		return vt_resize_buffers(swap_chain, count, width, height, format, flags);
	}

	static HRESULT STDMETHODCALLTYPE VtResizeBuffers1(IDXGISwapChain3* swap_chain, UINT count, UINT width, UINT height,
		DXGI_FORMAT format, UINT flags, const UINT* node_masks, IUnknown* const* queues)
	{
		InFlight in_flight;
		DropFramesForResize();
		return vt_resize_buffers1(swap_chain, count, width, height, format, flags, node_masks, queues);
	}

	static void STDMETHODCALLTYPE VtExecuteCommandLists(ID3D12CommandQueue* queue, UINT count, ID3D12CommandList* const* lists)
	{
		ExecuteChain(vt_execute_command_lists, queue, count, lists);
	}

	// d3d12.dll / dxgi.dll are found at runtime so the .asi doesn't pull DirectX 12 into Vulkan.
	static bool ReadVTables()
	{
		const HMODULE d3d12 = GetModuleHandleW(L"d3d12.dll");
		const HMODULE dxgi = LoadLibraryW(L"dxgi.dll");
		if (!d3d12 || !dxgi)
			return false;
		const auto create_device = reinterpret_cast<D3D12CreateDeviceFn>(GetProcAddress(d3d12, "D3D12CreateDevice"));
		const auto create_factory = reinterpret_cast<CreateDXGIFactory1Fn>(GetProcAddress(dxgi, "CreateDXGIFactory1"));
		if (!create_device || !create_factory)
			return false;

		WNDCLASSEXW window_class{sizeof(WNDCLASSEXW)};
		window_class.lpfnWndProc = DefWindowProcW;
		window_class.hInstance = GetModuleHandleW(nullptr);
		window_class.lpszClassName = L"EasyAimAssistDummyWindow";
		RegisterClassExW(&window_class);
		const HWND window = CreateWindowExW(0, window_class.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 64, 64, nullptr,
			nullptr, window_class.hInstance, nullptr);

		ID3D12Device* device = nullptr;
		ID3D12CommandQueue* queue = nullptr;
		IDXGIFactory2* factory = nullptr;
		IDXGISwapChain1* swap_chain1 = nullptr;
		IDXGISwapChain3* swap_chain3 = nullptr;
		bool ok = false;

		if (window && SUCCEEDED(create_device(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device))))
		{
			D3D12_COMMAND_QUEUE_DESC queue_desc{};
			queue_desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
			DXGI_SWAP_CHAIN_DESC1 swap_desc{};
			swap_desc.Width = 64;
			swap_desc.Height = 64;
			swap_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			swap_desc.SampleDesc.Count = 1;
			swap_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
			swap_desc.BufferCount = 2;
			swap_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

			if (SUCCEEDED(device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&queue))) &&
				SUCCEEDED(create_factory(IID_PPV_ARGS(&factory))) &&
				SUCCEEDED(factory->CreateSwapChainForHwnd(queue, window, &swap_desc, nullptr, nullptr, &swap_chain1)) &&
				SUCCEEDED(swap_chain1->QueryInterface(IID_PPV_ARGS(&swap_chain3))))
			{
				// The vtables live in dxgi.dll / d3d12.dll: they outlive these objects.
				swap_chain_vtable = *reinterpret_cast<void***>(swap_chain3);
				queue_vtable = *reinterpret_cast<void***>(queue);
				ok = true;
			}
		}

		SafeRelease(swap_chain3);
		SafeRelease(swap_chain1);
		SafeRelease(factory);
		SafeRelease(queue);
		SafeRelease(device);
		if (window)
			DestroyWindow(window);
		UnregisterClassW(window_class.lpszClassName, window_class.hInstance);
		return ok;
	}

	static bool Hook(void* target, void* detour, void** original, const char* name)
	{
		Log::Info("  {}: {}", name, RenderDiagnostics::DescribeCode(target));
		if (MH_CreateHook(target, detour, original) != MH_OK || MH_EnableHook(target) != MH_OK)
		{
			Log::Warn("Could not hook {}", name);
			return false;
		}
		hooked_targets.push_back(target);
		return true;
	}

	// The vtable is shared by every object of the class, the game's included.
	static bool PatchSlot(void** vtable, size_t index, void* detour, void** previous, const char* name)
	{
		void** slot = &vtable[index];
		DWORD protection = 0;
		if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &protection))
		{
			Log::Warn("Could not unprotect the {} vtable entry", name);
			return false;
		}
		*previous = *slot;
		InterlockedExchangePointer(slot, detour);
		VirtualProtect(slot, sizeof(void*), protection, &protection);
		slot_patches.push_back({slot, *previous, detour, name});
		return true;
	}

	static bool PatchVTables()
	{
		if (!swap_chain_vtable || !queue_vtable || !slot_patches.empty())
			return false;
		bool ok = PatchSlot(queue_vtable, kExecuteCommandListsSlot, reinterpret_cast<void*>(&VtExecuteCommandLists),
			reinterpret_cast<void**>(&vt_execute_command_lists), "ExecuteCommandLists");
		ok &= PatchSlot(swap_chain_vtable, kPresentSlot, reinterpret_cast<void*>(&VtPresent),
			reinterpret_cast<void**>(&vt_present), "Present");
		ok &= PatchSlot(swap_chain_vtable, kResizeBuffersSlot, reinterpret_cast<void*>(&VtResizeBuffers),
			reinterpret_cast<void**>(&vt_resize_buffers), "ResizeBuffers");
		ok &= PatchSlot(swap_chain_vtable, kPresent1Slot, reinterpret_cast<void*>(&VtPresent1),
			reinterpret_cast<void**>(&vt_present1), "Present1");
		ok &= PatchSlot(swap_chain_vtable, kResizeBuffers1Slot, reinterpret_cast<void*>(&VtResizeBuffers1),
			reinterpret_cast<void**>(&vt_resize_buffers1), "ResizeBuffers1");
		return ok;
	}

	static void RestoreVTables()
	{
		for (const SlotPatch& patch : slot_patches)
		{
			DWORD protection = 0;
			if (!VirtualProtect(patch.slot, sizeof(void*), PAGE_READWRITE, &protection))
				continue;
			if (InterlockedCompareExchangePointer(patch.slot, patch.previous, patch.detour) != patch.detour)
				Log::Warn("Another program replaced the {} vtable entry after us; it may crash once this .asi is gone",
					patch.name);
			VirtualProtect(patch.slot, sizeof(void*), protection, &protection);
		}
		slot_patches.clear();
	}

	static std::string PresentHookState()
	{
		if (!present_target)
			return "Present isn't hooked.";
		if (std::memcmp(present_target, present_patch, sizeof(present_patch)) == 0)
			return "Our Present hook is still in place.";
		return std::format("Another program wrote over our Present hook (now {}).",
			RenderDiagnostics::DescribeCode(present_target));
	}

	bool Install()
	{
		RenderDiagnostics::LogGraphicsSetup();

		for (int i = 0; i < 100 && !GetModuleHandleW(L"d3d12.dll"); ++i)
			Sleep(100);
		if (!GetModuleHandleW(L"d3d12.dll"))
		{
			Log::Warn("The game is running on Vulkan (d3d12.dll isn't loaded), so there is no overlay or menu. Aim assist "
					  "still works with the settings in the .ini. For the menu: Settings > Graphics > Graphics API > "
					  "DirectX 12, then restart the game.");
			return false;
		}

		if (!ReadVTables())
		{
			Log::Error("Overlay disabled: could not create a DirectX 12 test device");
			return false;
		}

		if (MH_Initialize() != MH_OK)
		{
			Log::Error("Overlay disabled: MinHook failed to initialize");
			return false;
		}

		Log::Info("Hooking DirectX 12:");
		bool ok = Hook(queue_vtable[kExecuteCommandListsSlot], reinterpret_cast<void*>(&HookExecuteCommandLists),
			reinterpret_cast<void**>(&original_execute_command_lists), "ExecuteCommandLists");
		ok &= Hook(swap_chain_vtable[kPresentSlot], reinterpret_cast<void*>(&HookPresent),
			reinterpret_cast<void**>(&original_present), "Present");
		if (ok)
		{
			present_target = static_cast<uint8_t*>(swap_chain_vtable[kPresentSlot]);
			std::memcpy(present_patch, present_target, sizeof(present_patch));
		}
		ok &= Hook(swap_chain_vtable[kResizeBuffersSlot], reinterpret_cast<void*>(&HookResizeBuffers),
			reinterpret_cast<void**>(&original_resize_buffers), "ResizeBuffers");
		Hook(swap_chain_vtable[kPresent1Slot], reinterpret_cast<void*>(&HookPresent1),
			reinterpret_cast<void**>(&original_present1), "Present1");
		Hook(swap_chain_vtable[kResizeBuffers1Slot], reinterpret_cast<void*>(&HookResizeBuffers1),
			reinterpret_cast<void**>(&original_resize_buffers1), "ResizeBuffers1");
		if (!ok)
		{
			Uninstall();
			Log::Error("Overlay disabled: the DirectX 12 hooks could not be installed");
			return false;
		}
		installed = true;
		Log::Info("DirectX 12 hooks installed{}", GetModuleHandleW(L"vulkan-1.dll") ? " (vulkan-1.dll is also loaded)" : "");
		return true;
	}

	void Monitor()
	{
		static ULONGLONG window_start = 0;
		static uint64_t ticks = 0;
		static uint64_t last_frames = 0;
		static uint64_t last_work = 0;
		static int bad_seconds = 0;
		static bool drawing_logged = false;
		static bool vtables_tried = false;
		static bool verdict_logged = false;

		if (!installed.load() || overlay_failed.load() || verdict_logged)
			return;
		++ticks;
		const ULONGLONG now = GetTickCount64();
		if (window_start == 0)
		{
			window_start = now;
			last_frames = frames_presented.load();
			last_work = game_work.load();
			ticks = 0;
			return;
		}
		if (now - window_start < 1000)
			return;

		const uint64_t frames = frames_presented.load();
		const uint64_t work = game_work.load();
		const uint64_t game_frames = ticks;
		const uint64_t new_frames = frames - last_frames;
		const uint64_t new_work = work - last_work;
		window_start = now;
		last_frames = frames;
		last_work = work;
		ticks = 0;
		if (game_frames < 10)
			return;

		if (overlay_running.load() && new_frames > 0)
		{
			if (!drawing_logged)
				Log::Info("Overlay is drawing ({} frames in the last second{})", new_frames,
					slot_patches.empty() ? "" : ", through the vtable hooks");
			drawing_logged = true;
			bad_seconds = 0;
			return;
		}
		if (++bad_seconds < 5)
			return;
		bad_seconds = 0;
		drawing_logged = false;

		const bool queue_found = game_queue.load() != nullptr;
		if (!vtables_tried)
		{
			vtables_tried = true;
			Log::Warn("The game ran {} frames in the last second but {} reached our Present hook ({} DirectX 12 command "
					  "batches, game queue {}). {}",
				game_frames, new_frames, new_work, queue_found ? "found" : "not found", PresentHookState());
			if (PatchVTables())
				Log::Info("Switching to vtable hooks");
			else
				Log::Error("Could not switch to vtable hooks");
			return;
		}

		verdict_logged = true;
		const std::string api = RenderDiagnostics::GameApiSetting();
		if (frames == 0 && work == 0)
			Log::Warn("No DirectX 12 work from the game at all: it is drawing with Vulkan, so there is no menu or circle (aim "
					  "assist still works). Its settings file says Graphics API = {}.{}",
				api.empty() ? "unknown" : api,
				api == "DX12" ? " The game only switches API after a restart; if it already was restarted, send this log."
							  : " For the menu: Settings > Graphics > Graphics API > DirectX 12, then restart the game.");
		else if (frames == 0)
			Log::Warn("The game draws with DirectX 12 ({} command batches) but never presents through the swap chain hooks, "
					  "even through the vtable. Something in the game folder or an overlay presents for it (see the DLL list "
					  "near the top of this log). No menu or circle; aim assist still works. Please send this log.",
				work);
		else
			Log::Warn("Frames reach the overlay but it still isn't drawing (game queue {}). No menu or circle; aim assist "
					  "still works. Please send this log.",
				queue_found ? "found" : "not found");
	}

	bool IsInstalled()
	{
		return installed.load();
	}

	void Uninstall()
	{
		for (void* target : hooked_targets)
			MH_DisableHook(target);
		hooked_targets.clear();
		RestoreVTables();
		installed = false;

		// Let calls already inside our detours finish (up to 2 s) before the .asi unmaps.
		Sleep(20);
		for (int i = 0; i < 200 && calls_in_flight.load() > 0; ++i)
			Sleep(10);
		MH_Uninitialize();

		std::lock_guard lock(render_mutex);
		ReleaseDevice();
		if (r.overlay_ready)
		{
			UI::Shutdown();
			r.overlay_ready = false;
		}
	}

}
