#pragma once

#include <imgui.h>

#include <string>

namespace Widgets::Anim {

	float EaseOutCubic(float t);
	float EaseInOutCubic(float t);
	float EaseOutBack(float t);

	float Approach(float current, float target, float speed, float dt);
	float Smooth(ImGuiID id, float target, float speed = 12.0f);
	float SmoothDamp(float current, float target, float& velocity, float smooth_time, float dt);

	int TypewriterLength(const char* text, float elapsed, float chars_per_second);

	ImVec4 Lerp(const ImVec4& a, const ImVec4& b, float t);
	ImU32 LerpColor(ImU32 a, ImU32 b, float t);
	ImU32 WithAlpha(ImU32 color, float alpha);

	struct TypewriterState
	{
		std::string Current;
		std::string Displayed;
		float CharAccum = 0.0f;
		float CursorTimer = 0.0f;
		bool Typing = false;

		void Set(const std::string& text);
		void Update(float dt, float chars_per_second);
		bool Done() const;
		const std::string& GetDisplayed() const;
		bool CursorVisible() const;
	};

}
