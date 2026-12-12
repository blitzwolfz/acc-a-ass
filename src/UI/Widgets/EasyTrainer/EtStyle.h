#pragma once

#include <imgui.h>

namespace Widgets::Et {

	struct Palette {
		const char* name;
		ImU32 background;
		ImU32 background_light;
		ImU32 accent;
		ImU32 text;
		ImU32 text_soft;
		ImU32 text_disabled;
		ImU32 border;
		ImU32 overlay;
	};

	int PaletteCount();
	const Palette& PaletteAt(int index);

	void SetPalette(int index);
	int CurrentPalette();
	const Palette& Colors();
	void UpdatePalette();
	void SetOpacity(float value);
	float Opacity();

	float Scale();
	float S(float value);
	float FontSize();

	ImU32 Overlay(int alpha);
	ImU32 ScaleAlpha(ImU32 color, float alpha);
	ImU32 LerpColor(ImU32 a, ImU32 b, float t);

	ImVec2 TextSize(const char* text, float size);
	void Text(ImDrawList* draw, ImVec2 pos, ImU32 color, const char* text, float size);

	namespace Layout {
		inline constexpr float OptionHeight = 32.0f;
		inline constexpr float Padding = 12.0f;
		inline constexpr float Spacing = 3.0f;
		inline constexpr float Rounding = 8.0f;
		inline constexpr float HeaderHeight = 48.0f;
	}

}
