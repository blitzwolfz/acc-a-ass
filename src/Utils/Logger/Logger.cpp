#include "Common.hpp"

#include "Utils/Logger/Logger.hpp"

#include <cstdio>
#include <share.h>

namespace Log {

	static std::mutex mutex;
	static FILE* file = nullptr;

	bool Init(const std::filesystem::path& path)
	{
		std::lock_guard lock(mutex);
		if (!file)
			file = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
		return file != nullptr;
	}

	void Write(const char* level, std::string_view message)
	{
		SYSTEMTIME time{};
		GetLocalTime(&time);
		const std::string line = std::format("[{:02}:{:02}:{:02}.{:03}] [{}] {}\n", time.wHour, time.wMinute, time.wSecond,
			time.wMilliseconds, level, message);

		std::lock_guard lock(mutex);
		OutputDebugStringA(line.c_str());
		if (file)
		{
			std::fwrite(line.data(), 1, line.size(), file);
			std::fflush(file);
		}
	}

}
