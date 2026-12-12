#include "Animation/Animation.h"

#include <algorithm>
#include <cmath>

namespace Widgets::Anim {

	float EaseOutCubic(float t)
	{
		t = std::clamp(t, 0.0f, 1.0f);
		const float u = 1.0f - t;
		return 1.0f - u * u * u;
	}

	float EaseInOutCubic(float t)
	{
		t = std::clamp(t, 0.0f, 1.0f);
		return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) * 0.5f;
	}

	float EaseOutBack(float t)
	{
		t = std::clamp(t, 0.0f, 1.0f);
		constexpr float c1 = 1.70158f;
		constexpr float c3 = c1 + 1.0f;
		const float u = t - 1.0f;
		return 1.0f + c3 * u * u * u + c1 * u * u;
	}

	float Approach(float current, float target, float speed, float dt)
	{
		return current + (target - current) * (1.0f - std::exp(-speed * dt));
	}

	float SmoothDamp(float current, float target, float& velocity, float smooth_time, float dt)
	{
		if (dt <= 0.0f)
			return current;
		smooth_time = std::max(0.0001f, smooth_time);
		const float omega = 2.0f / smooth_time;
		const float x = omega * dt;
		const float decay = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
		const float change = current - target;
		const float temp = (velocity + omega * change) * dt;
		velocity = (velocity - omega * temp) * decay;
		float output = target + (change + temp) * decay;
		if ((target - current > 0.0f) == (output > target))
		{
			output = target;
			velocity = 0.0f;
		}
		return output;
	}

	int TypewriterLength(const char* text, float elapsed, float chars_per_second)
	{
		int length = 0;
		int shown = 0;
		const int wanted = static_cast<int>(elapsed * chars_per_second);
		while (text[length] != '\0' && shown < wanted)
		{
			++length;
			while ((static_cast<unsigned char>(text[length]) & 0xC0) == 0x80)
				++length;
			++shown;
		}
		return length;
	}

	float Smooth(ImGuiID id, float target, float speed)
	{
		ImGuiStorage* storage = ImGui::GetStateStorage();
		float value = storage->GetFloat(id, target);
		const float k = 1.0f - std::exp(-speed * ImGui::GetIO().DeltaTime);
		value += (target - value) * k;
		if (std::fabs(target - value) < 0.0005f)
			value = target;
		storage->SetFloat(id, value);
		return value;
	}

	ImVec4 Lerp(const ImVec4& a, const ImVec4& b, float t)
	{
		return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
	}

	ImU32 LerpColor(ImU32 a, ImU32 b, float t)
	{
		return ImGui::GetColorU32(Lerp(ImGui::ColorConvertU32ToFloat4(a), ImGui::ColorConvertU32ToFloat4(b), t));
	}

	ImU32 WithAlpha(ImU32 color, float alpha)
	{
		ImVec4 c = ImGui::ColorConvertU32ToFloat4(color);
		c.w *= alpha;
		return ImGui::ColorConvertFloat4ToU32(c);
	}

	void TypewriterState::Set(const std::string& text)
	{
		if (text == Current)
			return;

		Current = text;
		CharAccum = 0.0f;
		CursorTimer = 0.0f;
		Typing = true;

		// Keep the shared prefix, cut on a whole UTF-8 character.
		size_t shared = 0;
		while (shared < Displayed.size() && shared < Current.size() && Displayed[shared] == Current[shared])
			shared++;
		while (shared > 0 && shared < Current.size() && (static_cast<unsigned char>(Current[shared]) & 0xC0) == 0x80)
			shared--;
		Displayed.resize(shared);
	}

	void TypewriterState::Update(float dt, float chars_per_second)
	{
		CursorTimer += dt;

		if (!Typing)
			return;

		if (Displayed.size() >= Current.size())
		{
			Typing = false;
			return;
		}

		CharAccum += chars_per_second * dt;
		while (CharAccum >= 1.0f && Displayed.size() < Current.size())
		{
			size_t next = Displayed.size() + 1;
			while (next < Current.size() && (static_cast<unsigned char>(Current[next]) & 0xC0) == 0x80)
				next++;
			Displayed.assign(Current, 0, next);
			CharAccum -= 1.0f;
		}
	}

	bool TypewriterState::Done() const
	{
		return !Typing && Displayed.size() == Current.size();
	}

	const std::string& TypewriterState::GetDisplayed() const
	{
		return Displayed;
	}

	bool TypewriterState::CursorVisible() const
	{
		return Typing && std::fmod(CursorTimer, 1.0f) < 0.5f;
	}

}
