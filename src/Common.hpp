#pragma once

// Precompiled header: included first by everything in src/.

#include <Windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <variant>
#include <vector>

// path::string() throws on characters outside the ANSI code page.
inline std::string PathToUtf8(const std::filesystem::path& path)
{
	const std::u8string text = path.u8string();
	return std::string(text.begin(), text.end());
}

#define EASY_AIM_NAME "Easy Aim Assist"
#define EASY_AIM_VERSION "0.2.0"
