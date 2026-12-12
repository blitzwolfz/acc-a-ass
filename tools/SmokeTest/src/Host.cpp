// Timeline (s, the fake world's clock): 1 aim | 4.5 hud_locked | 5 #100 dies | 6 keyboard menu | 8.6 menu_open |
//   10 pad menu | 12.3 menu_pad | 13.2 F9 x3 | 14.2 notices | 14.6 mouse drag | 16.5 menu_moved |
//   17 Theme list | 18.1 menu_dropdown | 19.3 unload, then 1 s more rendering
// --hostile-overlay: an "overlay" re-hooks Present every frame; no input, hud_hostile at 9.5
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <MinHook.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Host {

	static HWND g_hwnd = nullptr;
	static volatile bool g_keys[256] = {};
	static LARGE_INTEGER freq{}, start{};

	using GetAsyncKeyStateFn = SHORT(WINAPI*)(int);
	using GetForegroundWindowFn = HWND(WINAPI*)();
	using GetCursorPosFn = BOOL(WINAPI*)(LPPOINT);
	static GetAsyncKeyStateFn real_get_async_key_state = nullptr;
	static GetForegroundWindowFn real_get_foreground_window = nullptr;
	static GetCursorPosFn real_get_cursor_pos = nullptr;

	static SHORT WINAPI FakeGetAsyncKeyState(int vk) { return (vk >= 0 && vk < 256 && g_keys[vk]) ? SHORT(0x8000) : 0; }
	static HWND WINAPI FakeGetForegroundWindow() { return g_hwnd; }

	static double Now()
	{
		LARGE_INTEGER c;
		QueryPerformanceCounter(&c);
		return double(c.QuadPart - start.QuadPart) / double(freq.QuadPart);
	}

	struct MouseWindow { double from, move_from, move_to; int x0, y0, x1, y1; };
	static const MouseWindow kMouseScript[] = {
		{15.0, 15.15, 15.45, 150, 100, 450, 160}, // the title: moves the menu 300, 60
		{15.7, 15.85, 16.20, 622, 369, 732, 529}, // the corner: bigger, 9 rows
	};

	static BOOL WINAPI FakeGetCursorPos(LPPOINT point)
	{
		if (!point) return FALSE;
		*point = {1270, 710};
		const double t = Now();
		for (const MouseWindow& m : kMouseScript)
		{
			if (t < m.from) break;
			const double f = t < m.move_from ? 0.0 : t >= m.move_to ? 1.0 : (t - m.move_from) / (m.move_to - m.move_from);
			*point = {LONG(m.x0 + (m.x1 - m.x0) * f), LONG(m.y0 + (m.y1 - m.y0) * f)};
		}
		ClientToScreen(g_hwnd, point);
		return TRUE;
	}

	struct KeyWindow { int vk; double from, to; };
	static const KeyWindow kScript[] = {
		{VK_F8, 6.0, 6.15},     // open the menu
		{VK_DOWN, 6.5, 6.6},    // "Aim"
		{VK_RETURN, 6.8, 6.9},  // open it
		{VK_DOWN, 7.1, 7.2},    // "Sticky Lock"
		{VK_DOWN, 7.4, 7.5},    // "Auto Switch"
		{VK_RETURN, 7.7, 7.8},  // turn it off
		{VK_DOWN, 7.90, 7.95},  // "Aim At"
		{VK_DOWN, 8.00, 8.05},  // "Pick Targets By"
		{VK_DOWN, 8.10, 8.15},  // over the "Feel" Break to "Aim Speed"
		{VK_DOWN, 8.20, 8.25},  // "Lock Circle" (the Ring slider)
		{VK_RIGHT, 8.30, 8.35}, // 15 -> 16 degrees
		{'X', 8.40, 8.45},      // mouse mode on ...
		{'X', 8.75, 8.80},      // ... and off again
		{VK_BACK, 9.0, 9.1},    // back to the first page
		{VK_F8, 9.4, 9.55},     // close the menu (saves the ini)
		{VK_F9, 13.2, 13.3},    // aim assist off (notification)
		{VK_F9, 13.4, 13.5},    // on
		{VK_F9, 13.6, 13.7},    // off again: the card shows "x2"
		{VK_F8, 14.6, 14.75},   // open the menu (on "HUD")
		{'X', 14.9, 14.95},     // mouse mode
		{VK_LBUTTON, 15.05, 15.55}, // drag the title
		{VK_LBUTTON, 15.75, 16.3},  // drag the corner
		{'X', 16.7, 16.75},     // mouse mode off
		{VK_DOWN, 16.9, 16.95}, // "Hotkeys"
		{VK_DOWN, 17.0, 17.05}, // "Settings"
		{VK_RETURN, 17.2, 17.3}, // open it, on "Theme"
		{VK_RETURN, 17.5, 17.6}, // open the Theme list
		{VK_DOWN, 17.7, 17.75}, // previews theme 1 ...
		{VK_DOWN, 17.85, 17.9}, // ... and 2
		{VK_RETURN, 18.3, 18.4}, // pick it
		{VK_BACK, 18.6, 18.7},  // back to the first page
		{VK_F8, 18.9, 19.05},   // close the menu (saves the ini)
	};

	static constexpr WORD kPadA = 0x1000, kPadB = 0x2000, kPadRB = 0x0200, kPadDown = 0x0002;
	struct PadWindow { WORD buttons; double from, to; };
	static const PadWindow kPadScript[] = {
		{kPadRB, 10.0, 10.4},   // hold RB...
		{kPadA, 10.15, 10.25},  // ...and A: opens the menu, must not press an option
		{kPadDown, 10.6, 10.7}, // "Targets"
		{kPadDown, 10.9, 11.0}, // "Game Assists"
		{kPadDown, 11.2, 11.3}, // "HUD"
		{kPadA, 11.5, 11.6},    // open it
		{kPadA, 11.9, 12.0},    // turn "Lock Circle" off
		{kPadB, 12.6, 12.7},    // back to the first page
		{kPadB, 13.0, 13.1},    // close the menu
	};
	static constexpr double kRunSeconds = 19.3;

	static bool SaveBitmap(HDC dc, HBITMAP bmp, int w, int h, const char* path)
	{
		BITMAPINFOHEADER bi{sizeof(bi)};
		bi.biWidth = w; bi.biHeight = h; bi.biPlanes = 1; bi.biBitCount = 32; bi.biCompression = BI_RGB;
		const DWORD size = DWORD(w) * h * 4;
		void* bits = std::malloc(size);
		if (!bits) return false;
		GetDIBits(dc, bmp, 0, h, bits, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS);
		BITMAPFILEHEADER bf{};
		bf.bfType = 0x4D42; bf.bfOffBits = sizeof(bf) + sizeof(bi); bf.bfSize = bf.bfOffBits + size;
		FILE* f = std::fopen(path, "wb");
		if (f)
		{
			std::fwrite(&bf, sizeof(bf), 1, f); std::fwrite(&bi, sizeof(bi), 1, f); std::fwrite(bits, size, 1, f);
			std::fclose(f);
		}
		std::free(bits);
		return f != nullptr;
	}

	// PW_RENDERFULLCONTENT reads the DirectX content even when another window covers ours.
	static void Capture(const char* name)
	{
		RECT rc; GetClientRect(g_hwnd, &rc);
		const int w = rc.right, h = rc.bottom;
		HDC wdc = GetDC(g_hwnd);
		HDC mem = CreateCompatibleDC(wdc);
		HBITMAP bmp = CreateCompatibleBitmap(wdc, w, h);
		SelectObject(mem, bmp);
		PrintWindow(g_hwnd, mem, PW_CLIENTONLY | 0x2 /*PW_RENDERFULLCONTENT*/);
		char path[MAX_PATH];
		std::snprintf(path, sizeof(path), "%s.bmp", name);
		SaveBitmap(mem, bmp, w, h, path);
		DeleteObject(bmp); DeleteDC(mem); ReleaseDC(g_hwnd, wdc);
		std::printf("[%5.2f] captured %s\n", Now(), path);
	}

	// Must match the struct in FakeScriptHook.cpp.
	struct Stats {
		int frames, disable_all, frontend, cursor, set_heading, set_pitch, targeting_mode, simulate_aim, unhandled;
		float max_err_after_settle_100, max_err_after_settle_101, final_err;
		int cam_target;
		int script_stopped;
		int disabled_accept, disabled_whistle, disabled_move, disabled_jump, disabled_look;
		int cursor_hand, cursor_style;
	};

	using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
	static PresentFn hostile_original = nullptr;
	static uint8_t* hostile_target = nullptr;
	static uint8_t hostile_bytes[5] = {};
	static int hostile_rehooks = 0;

	static HRESULT STDMETHODCALLTYPE HostilePresent(IDXGISwapChain* swap_chain, UINT sync, UINT flags)
	{
		return hostile_original(swap_chain, sync, flags);
	}

	static void KeepHostileHook()
	{
		if (!hostile_target || std::memcmp(hostile_target, hostile_bytes, sizeof(hostile_bytes)) == 0)
			return;
		DWORD old = 0;
		VirtualProtect(hostile_target, sizeof(hostile_bytes), PAGE_EXECUTE_READWRITE, &old);
		std::memcpy(hostile_target, hostile_bytes, sizeof(hostile_bytes));
		VirtualProtect(hostile_target, sizeof(hostile_bytes), old, &old);
		FlushInstructionCache(GetCurrentProcess(), hostile_target, sizeof(hostile_bytes));
		++hostile_rehooks;
	}

#define CHECK(x) do { if (FAILED(x)) { std::printf("FAILED: %s\n", #x); return 1; } } while (0)

	static int Run(int argc, char** argv)
	{
		const bool hostile = argc > 1 && std::strcmp(argv[1], "--hostile-overlay") == 0;
		SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
		QueryPerformanceFrequency(&freq);

		MH_Initialize();
		MH_CreateHookApi(L"user32", "GetAsyncKeyState", (LPVOID)&FakeGetAsyncKeyState, (LPVOID*)&real_get_async_key_state);
		MH_CreateHookApi(L"user32", "GetForegroundWindow", (LPVOID)&FakeGetForegroundWindow, (LPVOID*)&real_get_foreground_window);
		MH_CreateHookApi(L"user32", "GetCursorPos", (LPVOID)&FakeGetCursorPos, (LPVOID*)&real_get_cursor_pos);
		MH_EnableHook(MH_ALL_HOOKS);

		const HMODULE fake = LoadLibraryW(L"ScriptHookRDR2.dll");
		if (!fake) { std::printf("fake ScriptHookRDR2.dll missing\n"); return 1; }
		const auto fake_stats = reinterpret_cast<const Stats* (*)()>(GetProcAddress(fake, "FakeStats"));
		const auto fake_clock_start = reinterpret_cast<long long (*)()>(GetProcAddress(fake, "FakeClockStart"));

		// By full path, so it's the fake and not the system's xinput1_4.dll.
		using PadSetFn = void (*)(WORD);
		using PadReadsFn = LONG (*)();
		PadSetFn pad_set = nullptr;
		PadReadsFn pad_reads = nullptr;
		if (!hostile)
		{
			wchar_t pad_path[MAX_PATH] = {};
			GetModuleFileNameW(nullptr, pad_path, MAX_PATH);
			if (wchar_t* slash = wcsrchr(pad_path, L'\\')) wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - pad_path), L"xinput1_4.dll");
			const HMODULE pad = LoadLibraryW(pad_path);
			if (!pad) { std::printf("fake xinput1_4.dll missing\n"); return 1; }
			pad_set = reinterpret_cast<PadSetFn>(GetProcAddress(pad, "FakePadSet"));
			pad_reads = reinterpret_cast<PadReadsFn>(GetProcAddress(pad, "FakePadReads"));
		}

		WNDCLASSEXW wc{sizeof(wc)};
		wc.lpfnWndProc = DefWindowProcW;
		wc.hInstance = GetModuleHandleW(nullptr);
		wc.lpszClassName = L"EasyAimSmokeHost";
		wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
		RegisterClassExW(&wc);
		RECT r{0, 0, 1280, 720};
		AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
		g_hwnd = CreateWindowExW(0, wc.lpszClassName, L"EasyAimAssist smoke test (closes itself)", WS_OVERLAPPEDWINDOW,
			40, 40, r.right - r.left, r.bottom - r.top, nullptr, nullptr, wc.hInstance, nullptr);
		ShowWindow(g_hwnd, SW_SHOWNOACTIVATE);
		SetWindowPos(g_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

		ID3D12Device* device = nullptr;
		CHECK(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)));
		D3D12_COMMAND_QUEUE_DESC qd{};
		qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
		ID3D12CommandQueue* queue = nullptr;
		CHECK(device->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue)));
		IDXGIFactory4* factory = nullptr;
		CHECK(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
		DXGI_SWAP_CHAIN_DESC1 sd{};
		sd.Width = 1280; sd.Height = 720; sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sd.SampleDesc.Count = 1;
		sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.BufferCount = 3; sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
		IDXGISwapChain1* sc1 = nullptr;
		CHECK(factory->CreateSwapChainForHwnd(queue, g_hwnd, &sd, nullptr, nullptr, &sc1));
		IDXGISwapChain3* sc = nullptr;
		CHECK(sc1->QueryInterface(IID_PPV_ARGS(&sc)));

		D3D12_DESCRIPTOR_HEAP_DESC hd{};
		hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV; hd.NumDescriptors = 3;
		ID3D12DescriptorHeap* rtv_heap = nullptr;
		CHECK(device->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&rtv_heap)));
		const UINT rtv_size = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
		ID3D12Resource* buffers[3]{};
		ID3D12CommandAllocator* allocators[3]{};
		D3D12_CPU_DESCRIPTOR_HANDLE rtvs[3]{};
		UINT64 fence_values[3]{};
		for (UINT i = 0; i < 3; ++i)
		{
			CHECK(sc->GetBuffer(i, IID_PPV_ARGS(&buffers[i])));
			rtvs[i].ptr = rtv_heap->GetCPUDescriptorHandleForHeapStart().ptr + SIZE_T(i) * rtv_size;
			device->CreateRenderTargetView(buffers[i], nullptr, rtvs[i]);
			CHECK(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocators[i])));
		}
		ID3D12GraphicsCommandList* list = nullptr;
		CHECK(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocators[0], nullptr, IID_PPV_ARGS(&list)));
		list->Close();
		ID3D12Fence* fence = nullptr;
		CHECK(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
		HANDLE fence_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
		UINT64 fence_value = 0;

		if (hostile)
		{
			hostile_target = static_cast<uint8_t*>((*reinterpret_cast<void***>(sc))[8]);
			if (MH_CreateHook(hostile_target, (LPVOID)&HostilePresent, (LPVOID*)&hostile_original) != MH_OK ||
				MH_EnableHook(hostile_target) != MH_OK)
			{
				std::printf("could not set up the hostile overlay hook\n");
				return 1;
			}
			std::memcpy(hostile_bytes, hostile_target, sizeof(hostile_bytes));
		}

		if (fake_clock_start) start.QuadPart = fake_clock_start();
		else QueryPerformanceCounter(&start);
		const HMODULE asi = LoadLibraryW(L"EasyAimAssist.asi");
		std::printf("[%5.2f] EasyAimAssist.asi %s\n", Now(), asi ? "loaded" : "FAILED TO LOAD");
		std::printf("RESULT asi_loaded %d\n", asi ? 1 : 0);
		if (!asi) return 1;

		int frames = 0;
		auto render_frame = [&]() {
			MSG msg;
			while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }

			const double t = Now();
			for (int vk = 0; vk < 256; ++vk) g_keys[vk] = false;
			for (const KeyWindow& k : kScript)
				if (!hostile && t >= k.from && t < k.to) g_keys[k.vk] = true;
			if (pad_set)
			{
				WORD buttons = 0;
				for (const PadWindow& p : kPadScript)
					if (t >= p.from && t < p.to) buttons |= p.buttons;
				pad_set(buttons);
			}

			const UINT i = sc->GetCurrentBackBufferIndex();
			if (fence->GetCompletedValue() < fence_values[i])
			{
				fence->SetEventOnCompletion(fence_values[i], fence_event);
				WaitForSingleObject(fence_event, INFINITE);
			}
			allocators[i]->Reset();
			list->Reset(allocators[i], nullptr);
			D3D12_RESOURCE_BARRIER b{};
			b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
			b.Transition.pResource = buffers[i];
			b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
			b.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
			b.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
			list->ResourceBarrier(1, &b);
			const float color[4] = {0.36f, 0.30f, 0.22f, 1.0f};
			list->ClearRenderTargetView(rtvs[i], color, 0, nullptr);
			b.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
			b.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
			list->ResourceBarrier(1, &b);
			list->Close();
			ID3D12CommandList* lists[] = {list};
			queue->ExecuteCommandLists(1, lists);
			KeepHostileHook();
			sc->Present(1, 0);
			queue->Signal(fence, ++fence_value);
			fence_values[i] = fence_value;
			++frames;
		};

		bool captured_hud = false, captured_menu = false, captured_pad = false, captured_notices = false, captured_moved = false,
			captured_dropdown = false;
		while (Now() < kRunSeconds)
		{
			render_frame();
			const double t = Now();
			if (hostile)
			{
				if (!captured_hud && t >= 9.5) { Capture("hud_hostile"); captured_hud = true; }
				continue;
			}
			if (!captured_hud && t >= 4.5) { Capture("hud_locked"); captured_hud = true; }
			if (!captured_menu && t >= 8.6) { Capture("menu_open"); captured_menu = true; }
			if (!captured_pad && t >= 12.3) { Capture("menu_pad"); captured_pad = true; }
			if (!hostile && !captured_notices && t >= 14.2) { Capture("notices"); captured_notices = true; }
			if (!hostile && !captured_moved && t >= 16.5) { Capture("menu_moved"); captured_moved = true; }
			if (!hostile && !captured_dropdown && t >= 18.1) { Capture("menu_dropdown"); captured_dropdown = true; }
		}
		std::printf("RESULT host_frames %d\n", frames);
		std::printf("RESULT pad_reads %ld\n", pad_reads ? pad_reads() : 0L);
		std::printf("RESULT hostile_rehooks %d\n", hostile_rehooks);

		std::printf("[%5.2f] unloading EasyAimAssist.asi\n", Now());
		std::fflush(stdout);
		const double unload_start = Now();
		FreeLibrary(asi);
		std::printf("RESULT unload_seconds %.2f\n", Now() - unload_start);
		std::printf("RESULT unload_still_mapped %d\n", GetModuleHandleW(L"EasyAimAssist.asi") ? 1 : 0);
		const double resume = Now();
		while (Now() < resume + 1.0)
			render_frame();
		std::printf("RESULT unload_survived 1\n");
		if (fake_stats)
		{
			const Stats* s = fake_stats();
			std::printf("RESULT script_frames %d\nRESULT set_heading %d\nRESULT set_pitch %d\nRESULT disable_all %d\n"
						"RESULT frontend %d\nRESULT cursor %d\nRESULT unhandled_natives %d\n",
				s->frames, s->set_heading, s->set_pitch, s->disable_all, s->frontend, s->cursor, s->unhandled);
			std::printf("RESULT max_error_moving_target %.2f\nRESULT max_error_after_switch %.2f\nRESULT final_error %.2f\n"
						"RESULT final_target %d\nRESULT script_stopped %d\n",
				s->max_err_after_settle_100, s->max_err_after_settle_101, s->final_err, s->cam_target, s->script_stopped);
			std::printf("RESULT disabled_accept %d\nRESULT disabled_whistle %d\nRESULT disabled_move %d\nRESULT disabled_jump %d\n"
						"RESULT disabled_look %d\n",
				s->disabled_accept, s->disabled_whistle, s->disabled_move, s->disabled_jump, s->disabled_look);
			std::printf("RESULT cursor_hand %d\nRESULT cursor_style_last %d\n", s->cursor_hand, s->cursor_style);
		}
		std::fflush(stdout);
		TerminateProcess(GetCurrentProcess(), 0); // the mod's threads never exit
		return 0;
	}

}

int main(int argc, char** argv)
{
	return Host::Run(argc, argv);
}
