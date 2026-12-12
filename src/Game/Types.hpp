#pragma once

using Any = int;
using Hash = uint32_t;
using Entity = int;
using Ped = int;
using Player = int;
using ScrHandle = int;

// Script VM layout: every float sits in its own 8-byte slot.
struct alignas(8) NativeVector3 {
	float x = 0.0f;
	uint32_t _pad_x = 0;
	float y = 0.0f;
	uint32_t _pad_y = 0;
	float z = 0.0f;
	uint32_t _pad_z = 0;
};
static_assert(sizeof(NativeVector3) == 24, "NativeVector3 must match the script VM layout");
