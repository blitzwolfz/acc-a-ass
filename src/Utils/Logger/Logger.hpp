#pragma once

// Safe from any thread, DllMain included.
namespace Log {

	bool Init(const std::filesystem::path& file);
	void Write(const char* level, std::string_view message);

	template <typename... Args>
	void Info(std::format_string<Args...> fmt, Args&&... args)
	{
		Write("INFO", std::format(fmt, std::forward<Args>(args)...));
	}

	template <typename... Args>
	void Warn(std::format_string<Args...> fmt, Args&&... args)
	{
		Write("WARN", std::format(fmt, std::forward<Args>(args)...));
	}

	template <typename... Args>
	void Error(std::format_string<Args...> fmt, Args&&... args)
	{
		Write("ERROR", std::format(fmt, std::forward<Args>(args)...));
	}

}
