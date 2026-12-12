#include "Common.hpp"

#include "Functions/AimAssist/AimAssist.h"
#include "Functions/Hotkeys/Hotkeys.h"
#include "Functions/InputIgnore/InputIgnore.h"
#include "Hooks/Render/D3D12Hook.hpp"
#include "Invoker/Natives.hpp"
#include "Main/Module.hpp"
#include "ScriptHook/ScriptHook.hpp"
#include "UI/Navigation/Bindings.h"
#include "UI/Render.h"
#include "Utils/Logger/Logger.hpp"
#include "Utils/Settings/Settings.h"

#include <ShlObj.h>

namespace Module {

	static HMODULE module_handle = nullptr;
	static std::filesystem::path data_folder;

	static void IgnoreMenuInput()
	{
		Features::InputIgnore::Request request;
		request.Menu = UI::ShouldBlockGameInput();
		request.Controller = UI::IsControllerConnected();
		ImGuiKey pad_open[2] = {};
		const int pad_open_count = UI::Navigation::Bindings::PadOpenButtons(pad_open);
		request.ControllerY = pad_open_count == 2 && (pad_open[0] == ImGuiKey_GamepadFaceUp || pad_open[1] == ImGuiKey_GamepadFaceUp);
		request.MouseKeyX = UI::Navigation::Bindings::g_MouseKey == ImGuiKey_X;
		request.Mouse = UI::IsMouseModeActive();
		request.Capture = UI::IsCapturingKey();
		request.CursorStyle = UI::MouseCursorStyle();
		Features::InputIgnore::Tick(request);
	}

	static DWORD WINAPI RenderHookThread(LPVOID self);

	static void StartOverlayOnce()
	{
		static bool started = false;
		if (started)
			return;
		started = true;
		if (!UI::g_OverlayEnabled)
		{
			Log::Info("Overlay is off ([Overlay] Enable=0 in the ini): no menu or HUD, aim assist and hotkeys still work");
			return;
		}
		HMODULE self = nullptr;
		GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&RenderHookThread), &self);
		if (const HANDLE thread = CreateThread(nullptr, 0, RenderHookThread, self, 0, nullptr))
			CloseHandle(thread);
		else if (self)
			FreeLibrary(self);
	}

	// The script thread: natives may only be called from here.
	static void ScriptMain()
	{
		Log::Info("Script running (story mode loaded)");
		StartOverlayOnce();
		while (true)
		{
			D3D12Hook::Monitor();
			Features::Hotkeys::Tick();
			IgnoreMenuInput();
			Features::Aim::AimAssist::Tick();
			ScriptHook::Wait(0);
		}
	}

	static DWORD WINAPI RenderHookThread(LPVOID self)
	{
		D3D12Hook::Install();
		FreeLibraryAndExitThread(static_cast<HMODULE>(self), 0);
	}

	static std::filesystem::path DocumentsFolder()
	{
		PWSTR path = nullptr;
		std::filesystem::path result;
		if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &path)))
			result = path;
		CoTaskMemFree(path);
		return result;
	}

	static bool OpenDataFolder(const std::filesystem::path& asi)
	{
		const std::wstring stem = asi.stem().wstring();
		data_folder = asi.parent_path();
		if (Log::Init(data_folder / (stem + L".log")))
			return false;

		const std::filesystem::path documents = DocumentsFolder();
		if (!documents.empty())
		{
			std::error_code error;
			std::filesystem::create_directories(documents / L"EasyAimAssist", error);
			if (Log::Init(documents / L"EasyAimAssist" / (stem + L".log")))
			{
				data_folder = documents / L"EasyAimAssist";
				return true;
			}
		}
		return true;
	}

	HMODULE Handle()
	{
		return module_handle;
	}

	std::filesystem::path Path()
	{
		wchar_t buffer[MAX_PATH] = {};
		GetModuleFileNameW(module_handle, buffer, MAX_PATH);
		return buffer;
	}

}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved)
{
	switch (reason)
	{
	case DLL_PROCESS_ATTACH:
	{
		Module::module_handle = module;
		DisableThreadLibraryCalls(module);

		const std::filesystem::path asi = Module::Path();
		const bool fell_back = Module::OpenDataFolder(asi);
		Log::Info("{} {} loading from {}", EASY_AIM_NAME, EASY_AIM_VERSION, PathToUtf8(asi));
		if (fell_back)
			Log::Warn("Windows won't let the game write to its own folder, so the log and settings are in {}",
				PathToUtf8(Module::data_folder));
		Settings::Load(Module::data_folder / (asi.stem().wstring() + L".ini"));

		if (!ScriptHook::Bind())
		{
			Log::Error("Not starting: ScriptHookRDR2.dll is missing from the game folder, or it isn't Script Hook RDR2");
			break;
		}
		ScriptHook::ScriptRegister(module, Module::ScriptMain);
		Log::Info("Registered with Script Hook; waiting for story mode to load");
		break;
	}
	case DLL_PROCESS_DETACH:
		ScriptHook::ScriptUnregister(module);
		if (!reserved)
		{
			Log::Info("Unloading");
			D3D12Hook::Uninstall();
		}
		break;
	}
	return TRUE;
}
