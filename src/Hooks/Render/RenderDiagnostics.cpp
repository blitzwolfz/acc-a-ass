#include "Common.hpp"

#include "Hooks/Render/RenderDiagnostics.hpp"

#include "Utils/Logger/Logger.hpp"

#include <Psapi.h>
#include <ShlObj.h>
#include <cwctype>
#include <fstream>
#include <iterator>

namespace RenderDiagnostics {

	static std::filesystem::path ModulePath(HMODULE module)
	{
		wchar_t buffer[MAX_PATH * 4] = {};
		const DWORD length = GetModuleFileNameW(module, buffer, static_cast<DWORD>(std::size(buffer)));
		return std::filesystem::path(std::wstring(buffer, length));
	}

	static std::wstring Lower(std::wstring text)
	{
		for (wchar_t& c : text)
			c = static_cast<wchar_t>(std::towlower(c));
		return text;
	}

	static std::filesystem::path SettingsFile()
	{
		PWSTR documents = nullptr;
		std::filesystem::path result;
		if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &documents)))
			result = std::filesystem::path(documents) / L"Rockstar Games" / L"Red Dead Redemption 2" / L"Settings" /
					 L"system.xml";
		CoTaskMemFree(documents);
		return result;
	}

	std::string GameApiSetting()
	{
		const std::filesystem::path path = SettingsFile();
		if (path.empty())
			return {};
		std::ifstream file(path, std::ios::binary);
		if (!file)
			return {};
		const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

		constexpr std::string_view kPrefix = "kSettingAPI_";
		const size_t at = text.find(kPrefix);
		if (at == std::string::npos)
			return {};
		size_t end = at + kPrefix.size();
		while (end < text.size() && std::isalnum(static_cast<unsigned char>(text[end])))
			++end;
		return text.substr(at + kPrefix.size(), end - at - kPrefix.size());
	}

	void LogGraphicsSetup()
	{
		const std::string api = GameApiSetting();
		if (api.empty())
			Log::Info("Game settings file: couldn't read the Graphics API from {}", PathToUtf8(SettingsFile()));
		else
			Log::Info("Game settings file asks for Graphics API: {}", api);

		for (const wchar_t* name : {L"d3d12.dll", L"dxgi.dll", L"vulkan-1.dll"})
		{
			const HMODULE module = GetModuleHandleW(name);
			Log::Info("  {}: {}", PathToUtf8(name), module ? PathToUtf8(ModulePath(module)) : "not loaded");
		}

		std::vector<HMODULE> modules(1024);
		DWORD needed = 0;
		if (!K32EnumProcessModules(GetCurrentProcess(), modules.data(), static_cast<DWORD>(modules.size() * sizeof(HMODULE)),
				&needed))
			return;
		modules.resize(std::min<size_t>(modules.size(), needed / sizeof(HMODULE)));

		wchar_t windows_buffer[MAX_PATH] = {};
		GetWindowsDirectoryW(windows_buffer, MAX_PATH);
		const std::wstring windows = Lower(windows_buffer) + L"\\";
		const HMODULE exe = GetModuleHandleW(nullptr);

		std::string list;
		for (const HMODULE module : modules)
		{
			if (module == exe)
				continue;
			const std::filesystem::path path = ModulePath(module);
			if (Lower(path.wstring()).starts_with(windows))
				continue;
			if (!list.empty())
				list += ", ";
			list += PathToUtf8(path.filename());
		}
		Log::Info("DLLs not from Windows: {}", list.empty() ? "none" : list);
	}

	bool LooksHooked(const void* address) // OPUS HELP ME
	{
		const auto* b = static_cast<const uint8_t*>(address);
		return b[0] == 0xE9 ||                                                     // jmp rel32
			   (b[0] == 0xFF && b[1] == 0x25) ||                                   // jmp [rip+x]
			   (b[0] == 0x48 && b[1] == 0xB8 && b[10] == 0xFF && b[11] == 0xE0) || // mov rax, imm64; jmp rax
			   (b[0] == 0x49 && b[1] == 0xBB && b[10] == 0x41 && b[11] == 0xFF);   // mov r11, imm64; jmp r11
	}

	std::string DescribeCode(const void* address)
	{
		HMODULE module = nullptr;
		std::string where;
		if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				static_cast<LPCWSTR>(address), &module))
			where = std::format("{}+0x{:X}", PathToUtf8(ModulePath(module).filename()),
				reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(module));
		else
			where = std::format("0x{:X} (not inside a DLL)", reinterpret_cast<uintptr_t>(address));

		const auto* b = static_cast<const uint8_t*>(address);
		return std::format("{}, starts {:02X} {:02X} {:02X} {:02X} {:02X} {:02X}{}", where, b[0], b[1], b[2], b[3], b[4], b[5],
			LooksHooked(address) ? " (a jump: another program hooked it first)" : "");
	}

}
