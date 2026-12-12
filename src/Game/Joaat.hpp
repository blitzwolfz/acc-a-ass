#pragma once

#include "Game/Types.hpp"

constexpr Hash Joaat(std::string_view text)
{
	uint32_t hash = 0;
	for (const char raw : text)
	{
		const char c = (raw >= 'A' && raw <= 'Z') ? static_cast<char>(raw - 'A' + 'a') : raw;
		hash += static_cast<uint8_t>(c);
		hash += hash << 10;
		hash ^= hash >> 6;
	}
	hash += hash << 3;
	hash ^= hash >> 11;
	hash += hash << 15;
	return hash;
}

static_assert(Joaat("INPUT_AIM") == 0xF84FA74F, "joaat check: INPUT_AIM");
static_assert(Joaat("INPUT_ATTACK") == 0x07CE1E61, "joaat check: INPUT_ATTACK");
