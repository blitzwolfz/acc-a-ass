#include "Common.hpp"

#include "ScriptHook/ScriptHook.hpp"

#include "Utils/Logger/Logger.hpp"

namespace ScriptHook {

	// main.h signatures, exported as plain C++ functions (MSVC-mangled names).
	using ScriptRegisterFn = void (*)(HMODULE, void (*)());
	using ScriptUnregisterFn = void (*)(HMODULE);
	using ScriptWaitFn = void (*)(DWORD);
	using NativeInitFn = void (*)(UINT64);
	using NativePush64Fn = void (*)(UINT64);
	using NativeCallFn = PUINT64 (*)();
	using WorldGetAllPedsFn = int (*)(int*, int);

	struct Exports {
		ScriptRegisterFn scriptRegister = nullptr;
		ScriptUnregisterFn scriptUnregister = nullptr;
		ScriptWaitFn scriptWait = nullptr;
		NativeInitFn nativeInit = nullptr;
		NativePush64Fn nativePush64 = nullptr;
		NativeCallFn nativeCall = nullptr;
		WorldGetAllPedsFn worldGetAllPeds = nullptr;
	};

	static Exports api;
	static bool bound = false;

	static FARPROC FindExport(HMODULE module, const char* name, const char* mangled)
	{
		if (FARPROC address = GetProcAddress(module, mangled))
			return address;
		if (FARPROC address = GetProcAddress(module, name))
			return address;

		const auto* base = reinterpret_cast<const BYTE*>(module);
		const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
		const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
		const IMAGE_DATA_DIRECTORY& directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
		if (directory.VirtualAddress == 0)
			return nullptr;

		const auto* exports = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(base + directory.VirtualAddress);
		const auto* names = reinterpret_cast<const DWORD*>(base + exports->AddressOfNames);
		const std::string prefix = std::string("?") + name + "@@";
		for (DWORD i = 0; i < exports->NumberOfNames; ++i)
		{
			const char* export_name = reinterpret_cast<const char*>(base + names[i]);
			if (std::strncmp(export_name, prefix.c_str(), prefix.size()) != 0)
				continue;
			Log::Warn("ScriptHook export '{}' found as '{}' (expected '{}'): its signature may have changed", name, export_name,
				mangled);
			return GetProcAddress(module, export_name);
		}
		return nullptr;
	}

	template <typename T>
	static bool Resolve(HMODULE module, T& out, const char* name, const char* mangled)
	{
		out = reinterpret_cast<T>(FindExport(module, name, mangled));
		if (!out)
			Log::Error("ScriptHookRDR2.dll does not export '{}' ({})", name, mangled);
		return out != nullptr;
	}

	bool Bind()
	{
		if (bound)
			return true;

		HMODULE module = GetModuleHandleW(L"ScriptHookRDR2.dll");
		if (!module)
			module = LoadLibraryW(L"ScriptHookRDR2.dll");
		if (!module)
		{
			Log::Error("ScriptHookRDR2.dll is not loaded and could not be found next to RDR2.exe. Install Script Hook RDR2 "
					   "from http://www.dev-c.com/rdr2/scripthookrdr2/");
			return false;
		}

		bool ok = true;
		ok &= Resolve(module, api.scriptRegister, "scriptRegister", "?scriptRegister@@YAXPEAUHINSTANCE__@@P6AXXZ@Z");
		ok &= Resolve(module, api.scriptUnregister, "scriptUnregister", "?scriptUnregister@@YAXPEAUHINSTANCE__@@@Z");
		ok &= Resolve(module, api.scriptWait, "scriptWait", "?scriptWait@@YAXK@Z");
		ok &= Resolve(module, api.nativeInit, "nativeInit", "?nativeInit@@YAX_K@Z");
		ok &= Resolve(module, api.nativePush64, "nativePush64", "?nativePush64@@YAX_K@Z");
		ok &= Resolve(module, api.nativeCall, "nativeCall", "?nativeCall@@YAPEA_KXZ");
		ok &= Resolve(module, api.worldGetAllPeds, "worldGetAllPeds", "?worldGetAllPeds@@YAHPEAHH@Z");

		bound = ok;
		if (ok)
			Log::Info("Bound to ScriptHookRDR2.dll");
		return ok;
	}

	bool IsBound()
	{
		return bound;
	}

	void ScriptRegister(HMODULE module, ScriptMainFn main)
	{
		if (bound)
			api.scriptRegister(module, main);
	}

	void ScriptUnregister(HMODULE module)
	{
		if (bound)
			api.scriptUnregister(module);
	}

	void Wait(DWORD milliseconds)
	{
		api.scriptWait(milliseconds);
	}

	void NativeInit(uint64_t hash)
	{
		api.nativeInit(hash);
	}

	void NativePush64(uint64_t value)
	{
		api.nativePush64(value);
	}

	uint64_t* NativeCall()
	{
		return api.nativeCall();
	}

	int WorldGetAllPeds(int* peds, int capacity)
	{
		return api.worldGetAllPeds(peds, capacity);
	}

}
