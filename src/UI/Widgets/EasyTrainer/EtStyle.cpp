#include "EasyTrainer/EtStyle.h"

#include "Animation/Animation.h"

#include <algorithm>
#include <cmath>

namespace Widgets::Et {

	static constexpr ImU32 RGBA(int r, int g, int b, int a = 255)
	{
		return IM_COL32(r, g, b, a);
	}

	static const Palette kPalettes[] = {
		{"Default", RGBA(26, 26, 26, 245), RGBA(34, 34, 34, 245), RGBA(58, 110, 165), RGBA(255, 255, 255), RGBA(255, 255, 255, 175), RGBA(120, 140, 160), RGBA(80, 90, 110), RGBA(255, 255, 255)},
		{"Night City", RGBA(12, 16, 26, 245), RGBA(20, 27, 42, 245), RGBA(0, 190, 255), RGBA(232, 244, 255), RGBA(232, 244, 255, 175), RGBA(105, 130, 160), RGBA(40, 58, 86), RGBA(190, 225, 255)},
		{"Arasaka", RGBA(18, 12, 13, 245), RGBA(30, 19, 21, 245), RGBA(214, 38, 52), RGBA(255, 238, 236), RGBA(255, 238, 236, 175), RGBA(150, 108, 110), RGBA(86, 46, 50), RGBA(255, 220, 218)},
		{"Militech", RGBA(21, 22, 19, 245), RGBA(31, 33, 28, 245), RGBA(228, 158, 42), RGBA(242, 238, 226), RGBA(242, 238, 226, 175), RGBA(140, 138, 116), RGBA(74, 76, 62), RGBA(245, 236, 212)},
		{"Kang Tao", RGBA(13, 21, 20, 245), RGBA(20, 32, 30, 245), RGBA(38, 204, 164), RGBA(230, 250, 245), RGBA(230, 250, 245, 175), RGBA(98, 146, 136), RGBA(38, 78, 70), RGBA(200, 255, 238)},
		{"Afterlife", RGBA(19, 13, 25, 245), RGBA(30, 20, 39, 245), RGBA(226, 62, 196), RGBA(250, 240, 255), RGBA(250, 240, 255, 175), RGBA(146, 116, 166), RGBA(74, 50, 92), RGBA(240, 218, 255)},
		{"Netrunner", RGBA(9, 13, 10, 245), RGBA(15, 22, 16, 245), RGBA(118, 250, 96), RGBA(222, 255, 216), RGBA(222, 255, 216, 175), RGBA(98, 148, 100), RGBA(38, 72, 42), RGBA(200, 255, 190)},
		{"Badlands", RGBA(25, 19, 15, 245), RGBA(37, 28, 21, 245), RGBA(238, 116, 46), RGBA(255, 242, 228), RGBA(255, 242, 228, 175), RGBA(166, 134, 108), RGBA(94, 68, 50), RGBA(255, 232, 210)},
		{"Corpo", RGBA(17, 19, 25, 245), RGBA(26, 29, 38, 245), RGBA(212, 172, 82), RGBA(244, 242, 234), RGBA(244, 242, 234, 175), RGBA(128, 134, 150), RGBA(64, 70, 86), RGBA(238, 232, 216)},
		{"Neon", RGBA(20, 14, 34, 245), RGBA(31, 22, 50, 245), RGBA(255, 84, 156), RGBA(250, 240, 255), RGBA(250, 240, 255, 175), RGBA(148, 124, 184), RGBA(76, 58, 108), RGBA(235, 214, 255)},
		{"Monochrome", RGBA(16, 16, 16, 245), RGBA(27, 27, 27, 245), RGBA(232, 232, 232), RGBA(255, 255, 255), RGBA(255, 255, 255, 170), RGBA(128, 128, 128), RGBA(66, 66, 66), RGBA(255, 255, 255)},
		{"David", RGBA(16, 16, 18, 245), RGBA(27, 27, 30, 245), RGBA(255, 206, 46), RGBA(255, 250, 235), RGBA(255, 250, 235, 175), RGBA(96, 176, 166), RGBA(52, 92, 88), RGBA(255, 244, 210)},
		{"Lucy", RGBA(17, 14, 30, 245), RGBA(28, 24, 48, 245), RGBA(122, 236, 226), RGBA(240, 240, 255), RGBA(240, 240, 255, 175), RGBA(156, 136, 192), RGBA(66, 56, 104), RGBA(226, 220, 255)},
		{"Rebecca", RGBA(15, 14, 17, 245), RGBA(26, 23, 29, 245), RGBA(84, 236, 172), RGBA(240, 255, 248), RGBA(240, 255, 248, 175), RGBA(214, 112, 156), RGBA(86, 48, 72), RGBA(214, 255, 236)},
		{"Talia", RGBA(21, 23, 27, 245), RGBA(33, 36, 42, 245), RGBA(255, 118, 186), RGBA(244, 246, 250), RGBA(244, 246, 250, 175), RGBA(150, 156, 170), RGBA(82, 88, 100), RGBA(255, 228, 242)},
		{"D", RGBA(11, 15, 28, 245), RGBA(19, 25, 44, 245), RGBA(226, 50, 62), RGBA(232, 238, 255), RGBA(232, 238, 255, 175), RGBA(108, 124, 164), RGBA(40, 52, 88), RGBA(205, 218, 255)},
		{"Kingsley", RGBA(25, 21, 19, 245), RGBA(37, 31, 27, 245), RGBA(244, 206, 118), RGBA(255, 247, 234), RGBA(255, 247, 234, 175), RGBA(170, 148, 122), RGBA(98, 82, 64), RGBA(255, 238, 212)},
		{"Roman", RGBA(20, 19, 17, 245), RGBA(32, 30, 27, 245), RGBA(140, 206, 96), RGBA(248, 246, 236), RGBA(248, 246, 236, 175), RGBA(196, 176, 120), RGBA(78, 74, 60), RGBA(240, 248, 220)},
	};

	static constexpr float kTransitionTime = 0.25f;

	static int current_index = 0;
	static Palette live = kPalettes[0];
	static Palette from = kPalettes[0];
	static double transition_start = -1.0;
	static float opacity = 1.0f;

	int PaletteCount()
	{
		return IM_ARRAYSIZE(kPalettes);
	}

	const Palette& PaletteAt(int index)
	{
		return kPalettes[std::clamp(index, 0, PaletteCount() - 1)];
	}

	void SetPalette(int index)
	{
		index = std::clamp(index, 0, PaletteCount() - 1);
		if (index == current_index)
			return;
		from = live;
		from.background = (from.background & ~IM_COL32_A_MASK) | (kPalettes[current_index].background & IM_COL32_A_MASK);
		from.background_light = (from.background_light & ~IM_COL32_A_MASK) | (kPalettes[current_index].background_light & IM_COL32_A_MASK);
		current_index = index;
		transition_start = ImGui::GetTime();
	}

	int CurrentPalette()
	{
		return current_index;
	}

	const Palette& Colors()
	{
		return live;
	}

	void UpdatePalette()
	{
		const Palette& to = kPalettes[current_index];
		const float t = transition_start < 0.0 ? 1.0f : Anim::EaseOutCubic(static_cast<float>(ImGui::GetTime() - transition_start) / kTransitionTime);
		live.name = to.name;
		live.background = ScaleAlpha(LerpColor(from.background, to.background, t), opacity);
		live.background_light = ScaleAlpha(LerpColor(from.background_light, to.background_light, t), opacity);
		live.accent = LerpColor(from.accent, to.accent, t);
		live.text = LerpColor(from.text, to.text, t);
		live.text_soft = LerpColor(from.text_soft, to.text_soft, t);
		live.text_disabled = LerpColor(from.text_disabled, to.text_disabled, t);
		live.border = LerpColor(from.border, to.border, t);
		live.overlay = LerpColor(from.overlay, to.overlay, t);
		if (t >= 1.0f)
		{
			transition_start = -1.0;
			from = to;
		}
	}

	void SetOpacity(float value)
	{
		opacity = std::clamp(value, 0.0f, 1.0f);
	}

	float Opacity()
	{
		return opacity;
	}

	float Scale()
	{
		return ImGui::GetFontSize() / 16.0f;
	}

	float S(float value)
	{
		return value * Scale();
	}

	float FontSize()
	{
		return ImGui::GetFontSize();
	}

	ImU32 Overlay(int alpha)
	{
		return (live.overlay & ~IM_COL32_A_MASK) | (static_cast<ImU32>(alpha) << IM_COL32_A_SHIFT);
	}

	ImU32 ScaleAlpha(ImU32 color, float alpha)
	{
		const float a = static_cast<float>((color >> IM_COL32_A_SHIFT) & 0xFF) * std::clamp(alpha, 0.0f, 1.0f);
		return (color & ~IM_COL32_A_MASK) | (static_cast<ImU32>(a + 0.5f) << IM_COL32_A_SHIFT);
	}

	ImU32 LerpColor(ImU32 a, ImU32 b, float t)
	{
		if (t <= 0.0f)
			return a;
		if (t >= 1.0f)
			return b;
		auto channel = [t](ImU32 x, ImU32 y, int shift) {
			const float cx = static_cast<float>((x >> shift) & 0xFF);
			const float cy = static_cast<float>((y >> shift) & 0xFF);
			return static_cast<ImU32>(std::floor(cx + (cy - cx) * t + 0.5f)) << shift;
		};
		return channel(a, b, IM_COL32_R_SHIFT) | channel(a, b, IM_COL32_G_SHIFT) | channel(a, b, IM_COL32_B_SHIFT) | channel(a, b, IM_COL32_A_SHIFT);
	}

	ImVec2 TextSize(const char* text, float size)
	{
		return ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
	}

	void Text(ImDrawList* draw, ImVec2 pos, ImU32 color, const char* text, float size)
	{
		draw->AddText(ImGui::GetFont(), size, pos, color, text);
	}

}
