#pragma once

namespace ScriptHook {

	using ScriptMainFn = void (*)();

	bool Bind();
	bool IsBound();

	void ScriptRegister(HMODULE module, ScriptMainFn main);
	void ScriptUnregister(HMODULE module);
	void Wait(DWORD milliseconds); // 0 = until the next frame

	// Script thread only.
	void NativeInit(uint64_t hash);
	void NativePush64(uint64_t value);
	uint64_t* NativeCall();

	int WorldGetAllPeds(int* peds, int capacity);

}
