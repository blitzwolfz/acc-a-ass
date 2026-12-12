#pragma once

#include <imgui.h>

namespace Widgets::Et {

	enum class ToggleShape {
		Orbit,
		Light,
		Switch
	};

	enum class SliderShape {
		Chevron,
		Ring,
		Track
	};

	enum class Align {
		Left,
		Center,
		Right
	};

	enum ListFlags {
		ListFlags_None = 0,
		ListFlags_NoBackground = 1 << 0,
	};

	enum DropdownFlags {
		DropdownFlags_None = 0,
		DropdownFlags_Preview = 1 << 0, // value follows the highlight; Back restores it
	};

	enum class InputDevice {
		Mouse,
		Keyboard,
		Gamepad
	};

	struct ListInfo {
		int current = 0; // 1-based; current and total skip Breaks
		int total = 0;
		int rows = 0;
	};

	bool BeginList(const char* id, ImVec2 size = ImVec2(0.0f, 0.0f), int flags = ListFlags_None);
	void EndList();

	void SetNextListSelection(int row);
	void SetNextListFade(float alpha, float offset_y);
	void SetNextListMouseBlocked();

	ListInfo LastListInfo();
	bool IsItemSelected();
	bool IsCapturing();
	void SuppressActivateUntilRelease();

	InputDevice LastInputDevice();
	void SetInputDevice(InputDevice device);

	bool Button(const char* label);
	bool SubMenu(const char* label);
	bool Toggle(const char* label, bool* value, ToggleShape shape = ToggleShape::Orbit);
	bool SliderFloat(const char* label, float* value, float min, float max, float step = 1.0f, const char* format = "%.0f",
		SliderShape shape = SliderShape::Chevron);
	bool SliderInt(const char* label, int* value, int min, int max, SliderShape shape = SliderShape::Chevron);
	bool Selector(const char* label, int* value, const char* const items[], int count);

	// The pick lands next frame, so value can be a view's local copy.
	bool Dropdown(const char* label, int* value, const char* const items[], int count, const char* const tips[] = nullptr,
		int flags = DropdownFlags_None);

	// Every frame, after the dropdown's list has ended; min..max is the menu it centers over.
	void DrawDropdown(ImVec2 min, ImVec2 max);
	bool IsDropdownOpen();
	void CloseDropdown();
	void Break(const char* text = "", Align align = Align::Left);
	bool KeyBind(const char* label, ImGuiKeyChord* chord);
	bool HoldButton(const char* label, float hold_seconds = 0.8f);
	void Meter(const char* label, float value, float min, float max, const char* format = "%.0f");
	bool LevelPips(const char* label, int* level, int max_level, bool locked = false);
	bool Radio(const char* label, int* value, int option);
	void ValueRow(const char* label, const char* value);

	void DrawKeycaps(ImDrawList* draw, ImGuiKeyChord chord, float right, float center_y, ImU32 border, ImU32 text);
	float KeycapsWidth(ImGuiKeyChord chord);

}
