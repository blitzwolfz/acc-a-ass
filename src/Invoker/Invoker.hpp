#pragma once

#include "Game/Types.hpp"
#include "ScriptHook/ScriptHook.hpp"

namespace Invoker {

	template <typename T>
	inline uint64_t ToSlot(T value)
	{
		static_assert(sizeof(T) <= sizeof(uint64_t), "native arguments are 64-bit slots");
		static_assert(std::is_trivially_copyable_v<T>, "native arguments must be trivially copyable");
		uint64_t slot = 0;
		std::memcpy(&slot, &value, sizeof(T));
		return slot;
	}

	template <typename R = void, typename... Args>
	inline R Invoke(uint64_t hash, Args... args)
	{
		ScriptHook::NativeInit(hash);
		(ScriptHook::NativePush64(ToSlot(args)), ...);
		const uint64_t* result = ScriptHook::NativeCall();
		if constexpr (!std::is_void_v<R>)
		{
			R out{};
			std::memcpy(&out, result, sizeof(R));
			return out;
		}
	}

}
