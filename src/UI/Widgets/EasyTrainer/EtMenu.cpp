#include "EasyTrainer/EtMenu.h"

#include "Animation/Animation.h"
#include "EasyTrainer/EtStyle.h"
#include "InputGlyph/InputGlyph.h"

#include <IconsFontAwesome6.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

namespace Widgets::Et {

	using Input = InputDevice;
	static Input last_input = Input::Keyboard;

	enum class HintKind {
		None,
		Text,
		Select,
		Hold,
		Adjust,
		Pick
	};

	struct ListMemory {
		int current = 0;
		float highlight_y = 0.0f;
		float highlight_velocity = 0.0f;
		bool placed = false;
		std::vector<char> selectable;
		HintKind hint = HintKind::None;
		std::string hint_text;
		float hint_alpha = 0.0f;
		float hint_inset = 0.0f;
		ImGuiID capture_id = 0;
		int capture_frame = 0;
		ImGuiID hold_id = 0;
		float hold_progress = 0.0f;
		bool hold_latched = false;
		ImGuiID drag_id = 0;
	};

	struct ListFrame {
		ListMemory* memory = nullptr;
		ImDrawList* draw = nullptr;
		float content_x = 0.0f;
		float content_width = 0.0f;
		float origin_y = 0.0f;
		int index = 0;
		std::vector<char> selectable;
		std::vector<float> row_y;
		bool focused = false;
		bool activate = false;
		bool moved = false;
		int adjust = 0;
		bool mouse_moved = false;
		HintKind next_hint = HintKind::None;
		const char* next_hint_text = nullptr;
		float next_hint_inset = 0.0f;
		bool last_selected = false;
		bool mouse_blocked = false;
		int fade_vertex = 0; // VtxBuffer index where this list starts
		float fade_alpha = 1.0f;
		float fade_offset = 0.0f;
	};

	struct Row {
		ImGuiID id = 0;
		int index = 0;
		ImVec2 min;
		ImVec2 max;
		float width = 0.0f;
		float height = 0.0f;
		bool hovered = false;
		bool selected = false;
		bool clicked = false;
		bool held = false;
		bool activated = false;
		float select = 0.0f;
		float hover = 0.0f;
		float press = 0.0f;
	};

	static std::unordered_map<ImGuiID, ListMemory> memories;
	static ListFrame frame;
	static bool in_list = false;

	static int next_selection = -1;
	static float next_fade_alpha = 1.0f;
	static float next_fade_offset = 0.0f;
	static bool suppress_activate = false;
	static bool next_mouse_blocked = false;
	static ListInfo last_info;
	static bool last_capturing = false;

	struct DropdownState {
		bool open = false;
		ImGuiID owner = 0;
		std::string label;
		std::vector<std::string> items;
		std::vector<std::string> tips;
		bool preview = false;
		int chosen = 0; // value at open (check mark)
		int current = 0;
		int first = 0;
		int opened_frame = -1;
		bool has_result = false;
		int result = 0;
		float alpha = 0.0f;
		float scroll = 0.0f; // in items, not pixels
		float highlight = 0.0f;
		float highlight_velocity = 0.0f;
		bool placed = false;
		float tip_height = -1.0f; // -1 = not measured
		float tip_width = 0.0f;
	};
	static DropdownState dropdown;

	static constexpr int kDropdownVisible = 7;
	static constexpr float kDropdownItemHeight = 28.0f;
	static constexpr float kDropdownPadding = 10.0f;
	static constexpr float kDropdownHeaderHeight = 30.0f;
	static constexpr float kDropdownMinWidth = 250.0f;
	static constexpr float kDropdownFadeSpeed = 20.0f;

	static constexpr float kHighlightSmoothTime = 0.085f;
	static constexpr float kHintFadeSpeed = 16.0f;
	static constexpr float kHintGlyphScale = 0.8f; // ~19 px glyphs in a 32 px row
	static constexpr float kValueGap = 10.0f;
	static constexpr float kValueScale = 0.95f;
	static constexpr float kPi = 3.14159265f;

	static float Dt()
	{
		return std::min(ImGui::GetIO().DeltaTime, 0.1f);
	}

	static ImVec2 Center(const Row& row)
	{
		return ImVec2((row.min.x + row.max.x) * 0.5f, (row.min.y + row.max.y) * 0.5f);
	}

	static float RowRight(const Row& row)
	{
		return row.max.x - S(Layout::Padding);
	}

	static float ControlWidth(ToggleShape shape = ToggleShape::Orbit)
	{
		switch (shape)
		{
		case ToggleShape::Light: return S(4.5f * 2.0f);
		case ToggleShape::Switch: return S(32.0f);
		default: return S(7.5f * 2.0f);
		}
	}

	static bool ActionPressed(ImGuiKey key, ImGuiKey pad, ImGuiKey stick, bool repeat = true)
	{
		if (key != ImGuiKey_None && ImGui::IsKeyPressed(key, repeat))
		{
			last_input = Input::Keyboard;
			return true;
		}
		if ((pad != ImGuiKey_None && ImGui::IsKeyPressed(pad, repeat)) || (stick != ImGuiKey_None && ImGui::IsKeyPressed(stick, repeat)))
		{
			last_input = Input::Gamepad;
			return true;
		}
		return false;
	}

	// Under NoMouse ImGui still gets the mouse position and buttons.
	static bool MouseUsable()
	{
		return (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NoMouse) == 0;
	}

	static bool ActivateDown()
	{
		return ImGui::IsKeyDown(ImGuiKey_Enter) || ImGui::IsKeyDown(ImGuiKey_KeypadEnter) || ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown);
	}

	static void SetHint(const Row& row, HintKind kind, float inset, const char* text = nullptr)
	{
		if (!row.selected)
			return;
		frame.next_hint = kind;
		frame.next_hint_text = text;
		frame.next_hint_inset = inset;
	}

	static Row BeginRow(bool selectable)
	{
		Row row;
		row.index = frame.index++;
		ImGui::PushID(row.index);
		row.id = ImGui::GetID("##row");
		row.min = ImGui::GetCursorScreenPos();
		row.width = ImGui::GetContentRegionAvail().x;
		row.height = S(Layout::OptionHeight);
		row.max = ImVec2(row.min.x + row.width, row.min.y + row.height);

		ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
		if (selectable && !frame.mouse_blocked)
		{
			row.clicked = ImGui::InvisibleButton("##row", ImVec2(row.width, row.height));
			row.hovered = ImGui::IsItemHovered();
			row.held = ImGui::IsItemActive();
		}
		else
		{
			ImGui::Dummy(ImVec2(row.width, row.height));
		}
		ImGui::PopItemFlag();

		frame.selectable.push_back(selectable ? 1 : 0);
		frame.row_y.push_back(row.min.y - frame.origin_y);

		ListMemory& memory = *frame.memory;
		if (selectable && ((row.hovered && frame.mouse_moved) || row.clicked || ImGui::IsItemActivated()))
		{
			memory.current = row.index;
			last_input = Input::Mouse;
		}
		row.selected = selectable && memory.current == row.index;
		frame.last_selected = row.selected;
		row.activated = selectable && (row.clicked || (row.selected && frame.activate));

		if (row.selected && frame.moved)
		{
			const float top = ImGui::GetWindowPos().y;
			const float bottom = top + ImGui::GetWindowSize().y;
			if (row.min.y < top || row.max.y > bottom)
				ImGui::SetScrollHereY(row.min.y < top ? 0.0f : 1.0f);
		}

		row.select = Anim::Smooth(ImGui::GetID("##sel"), row.selected ? 1.0f : 0.0f, 16.0f);
		row.hover = Anim::Smooth(ImGui::GetID("##hov"), row.hovered && !row.selected ? 1.0f : 0.0f, 16.0f);
		row.press = Anim::Smooth(ImGui::GetID("##prs"), row.held ? 1.0f : 0.0f, 30.0f);
		return row;
	}

	static void EndRow()
	{
		ImGui::PopID();
	}

	static void DrawBackground(const Row& row)
	{
		if (row.hover < 0.01f)
			return;
		frame.draw->AddRectFilled(row.min, row.max, ScaleAlpha(Colors().background_light, row.hover * 0.47f), S(Layout::Rounding));
	}

	static void DrawLabel(const Row& row, const char* label, float emphasis = 0.0f)
	{
		const float size = FontSize();
		const float amount = std::max({row.select, row.hover, emphasis});
		const ImVec2 pos(row.min.x + S(Layout::Padding + 4.0f * row.select), row.min.y + (row.height - size) * 0.5f);
		Text(frame.draw, pos, LerpColor(Colors().text_soft, Colors().text, amount), label, size);
	}

	static void DrawControlIcon(const Row& row, const char* icon, ImU32 color, float scale)
	{
		const float size = FontSize() * scale;
		const ImVec2 icon_size = TextSize(icon, size);
		const float column_center = RowRight(row) - ControlWidth() * 0.5f;
		Text(frame.draw, ImVec2(column_center - icon_size.x * 0.5f, Center(row).y - icon_size.y * 0.5f), color, icon, size);
	}

	static void DrawRect(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 color, float rounding, float thickness = 1.0f)
	{
		const float inset = thickness * 0.5f;
		draw->AddRect(ImVec2(min.x + inset, min.y + inset), ImVec2(max.x - inset, max.y - inset), color, std::max(0.0f, rounding - inset), thickness);
	}

	static void DrawHint(float x, float y, float width, float height)
	{
		ListMemory& memory = *frame.memory;
		if (memory.hint == HintKind::None || memory.hint_alpha < 0.01f)
			return;

		enum class PieceType { Text, Key, Button, Dpad, Mouse };
		struct Piece {
			PieceType type;
			ImGuiKey key = ImGuiKey_None;
			const char* text = nullptr;
		};
		Piece pieces[3];
		int count = 0;
		const auto add = [&](PieceType type, ImGuiKey key = ImGuiKey_None, const char* text = nullptr) {
			if (count < 3)
				pieces[count++] = Piece{ type, key, text };
		};
		const auto add_select = [&] {
			if (last_input == Input::Gamepad)
				add(PieceType::Button, ImGuiKey_GamepadFaceDown);
			else if (last_input == Input::Keyboard)
				add(PieceType::Key, ImGuiKey_Enter);
			else
				add(PieceType::Mouse);
		};
		const auto add_adjust = [&] {
			if (last_input == Input::Gamepad)
				add(PieceType::Dpad);
			else
			{
				add(PieceType::Key, ImGuiKey_LeftArrow);
				add(PieceType::Key, ImGuiKey_RightArrow);
			}
		};

		switch (memory.hint)
		{
		case HintKind::Text:
			add(PieceType::Text, ImGuiKey_None, memory.hint_text.c_str());
			break;
		case HintKind::Select:
			add_select();
			break;
		case HintKind::Hold:
			add(PieceType::Text, ImGuiKey_None, "Hold");
			add_select();
			break;
		case HintKind::Adjust:
			if (last_input == Input::Mouse)
				add(PieceType::Text, ImGuiKey_None, "Drag");
			else
				add_adjust();
			break;
		case HintKind::Pick:
			if (last_input == Input::Mouse)
				add(PieceType::Mouse);
			else
				add_adjust();
			break;
		default:
			break;
		}
		if (count == 0)
			return;

		const Palette& c = Colors();
		const float alpha = memory.hint_alpha;
		const float scale = S(kHintGlyphScale);
		const float text_size = FontSize() * 0.82f;
		const float glyph_gap = S(3.0f);
		const float text_gap = S(5.0f);

		float widths[3] = {};
		float total = 0.0f;
		for (int i = 0; i < count; ++i)
		{
			switch (pieces[i].type)
			{
			case PieceType::Text: widths[i] = TextSize(pieces[i].text, text_size).x; break;
			case PieceType::Key: widths[i] = InputGlyph::MeasureKey(pieces[i].key, scale); break;
			case PieceType::Button: widths[i] = InputGlyph::MeasureButton(pieces[i].key, scale); break;
			case PieceType::Dpad: widths[i] = InputGlyph::MeasureButton(ImGuiKey_GamepadDpadLeft, scale); break;
			case PieceType::Mouse: widths[i] = InputGlyph::MeasureMouse(scale); break;
			}
			total += widths[i];
			if (i > 0)
				total += pieces[i - 1].type == PieceType::Text ? text_gap : glyph_gap;
		}

		const float center_y = y + height * 0.5f;
		const float glyph_y = std::floor(center_y - InputGlyph::Height(scale) * 0.5f);
		float cursor = std::floor(x + width - S(Layout::Padding) - memory.hint_inset - total);
		for (int i = 0; i < count; ++i)
		{
			if (i > 0)
				cursor += pieces[i - 1].type == PieceType::Text ? text_gap : glyph_gap;
			const ImVec2 position(cursor, glyph_y);
			switch (pieces[i].type)
			{
			case PieceType::Text:
				Text(frame.draw, ImVec2(cursor, center_y - text_size * 0.5f), ScaleAlpha(c.text_disabled, alpha), pieces[i].text, text_size);
				break;
			case PieceType::Key: InputGlyph::DrawKey(frame.draw, position, pieces[i].key, scale, alpha); break;
			case PieceType::Button: InputGlyph::DrawButton(frame.draw, position, pieces[i].key, scale, alpha); break;
			case PieceType::Dpad:
				InputGlyph::DrawDpad(frame.draw, position, InputGlyph::Dpad_Left | InputGlyph::Dpad_Right, scale, alpha);
				break;
			case PieceType::Mouse: InputGlyph::DrawMouse(frame.draw, position, InputGlyph::MouseAction::Click, scale, alpha); break;
			}
			cursor += widths[i];
		}
	}

	static void DrawChevron(ImDrawList* draw, float cx, float cy, float size, bool left, ImU32 color, float thickness)
	{
		const float tip = left ? cx - size * 0.5f : cx + size * 0.5f;
		const float back = left ? cx + size * 0.5f : cx - size * 0.5f;
		draw->AddLine(ImVec2(back, cy - size), ImVec2(tip, cy), color, thickness);
		draw->AddLine(ImVec2(tip, cy), ImVec2(back, cy + size), color, thickness);
	}

	// turn: 0 = "v", 1 = "^"
	static void DrawArrow(ImDrawList* draw, float cx, float cy, float size, float turn, ImU32 color, float thickness)
	{
		const float angle = turn * kPi;
		const float cs = std::cos(angle);
		const float sn = std::sin(angle);
		const auto at = [&](float x, float y) { return ImVec2(cx + x * cs - y * sn, cy + x * sn + y * cs); };
		const ImVec2 points[3] = {at(-size, -size * 0.5f), at(0.0f, size * 0.5f), at(size, -size * 0.5f)};
		draw->AddPolyline(points, 3, color, thickness, ImDrawFlags_None);
	}

	static void OpenDropdown(ImGuiID owner, const char* label, int value, const char* const items[], int count, const char* const tips[], int flags)
	{
		dropdown.open = true;
		dropdown.owner = owner;
		dropdown.label = label;
		dropdown.items.assign(items, items + count);
		dropdown.tips.clear();
		if (tips)
			for (int i = 0; i < count; ++i)
				dropdown.tips.emplace_back(tips[i] ? tips[i] : "");
		dropdown.preview = (flags & DropdownFlags_Preview) != 0;
		dropdown.chosen = value;
		dropdown.current = value;
		dropdown.opened_frame = ImGui::GetFrameCount();
		dropdown.has_result = false;
		dropdown.placed = false;
		dropdown.tip_height = -1.0f;
	}

	static void FinishDropdown(bool pick)
	{
		if (!dropdown.open)
			return;
		dropdown.open = false;
		if (pick)
		{
			dropdown.result = dropdown.current;
			dropdown.has_result = true;
		}
		else if (dropdown.preview)
		{
			dropdown.result = dropdown.chosen;
			dropdown.has_result = true;
		}
	}

	static int KeycapNames(ImGuiKeyChord chord, const char* names[5])
	{
		int count = 0;
		if (chord & ImGuiMod_Ctrl)
			names[count++] = "Ctrl";
		if (chord & ImGuiMod_Shift)
			names[count++] = "Shift";
		if (chord & ImGuiMod_Alt)
			names[count++] = "Alt";
		if (chord & ImGuiMod_Super)
			names[count++] = "Win";
		const ImGuiKey key = static_cast<ImGuiKey>(chord & ~ImGuiMod_Mask_);
		if (key != ImGuiKey_None)
			names[count++] = ImGui::GetKeyName(key);
		return count;
	}

	static bool IsUnbindable(ImGuiKey key)
	{
		if (key >= ImGuiKey_LeftCtrl && key <= ImGuiKey_RightSuper)
			return true;
		if (key >= ImGuiKey_ReservedForModCtrl && key <= ImGuiKey_ReservedForModSuper)
			return true;
		if (key >= ImGuiKey_GamepadStart && key <= ImGuiKey_GamepadRStickDown)
			return true;
		return key >= ImGuiKey_MouseLeft && key <= ImGuiKey_MouseWheelY;
	}

	static float Snap(float value, float min, float max, float step)
	{
		if (step > 0.0f)
			value = min + std::round((value - min) / step) * step;
		return std::clamp(value, min, max);
	}

	static void DrawToggleControl(const Row& row, float on, bool value, ToggleShape shape)
	{
		const Palette& c = Colors();
		ImDrawList* draw = frame.draw;
		const float cy = Center(row).y;

		if (shape == ToggleShape::Orbit)
		{
			const float dot = S(3.0f);
			const float ring = S(7.5f);
			const ImVec2 center(RowRight(row) - ring, cy);
			const float radius = value ? dot + (ring - dot) * on : ring * 1.9f + (ring - ring * 1.9f) * on;
			if (on > 0.01f)
				draw->AddCircle(center, radius, ScaleAlpha(c.accent, on), 0, S(1.4f));
			draw->AddCircleFilled(center, dot, LerpColor(Overlay(80), c.accent, on));
		}
		else if (shape == ToggleShape::Switch)
		{
			const float width = S(32.0f);
			const float height = S(18.0f);
			const float inset = S(3.0f);
			const float radius = height * 0.5f;
			const ImVec2 min(RowRight(row) - width, cy - height * 0.5f);
			const ImVec2 max(min.x + width, min.y + height);
			draw->AddRectFilled(min, max, LerpColor(Overlay(22), c.accent, on), radius);
			DrawRect(draw, min, max, LerpColor(Overlay(45), c.accent, on), radius);
			const float knob_radius = radius - inset;
			const float knob_x = min.x + inset + knob_radius + (width - (inset + knob_radius) * 2.0f) * on;
			draw->AddCircleFilled(ImVec2(knob_x, min.y + radius), knob_radius, LerpColor(IM_COL32(160, 165, 175, 255), IM_COL32_WHITE, on));
		}
		else
		{
			const float radius = S(4.5f);
			const float glow = S(12.0f);
			const ImVec2 center(RowRight(row) - radius, cy);
			if (on > 0.01f)
			{
				constexpr int layers = 6;
				for (int layer = layers; layer >= 1; --layer)
				{
					const float t = static_cast<float>(layer) / layers;
					draw->AddCircleFilled(center, radius + (glow - radius) * t, ScaleAlpha(c.accent, 0.16f * on * (1.0f - t)));
				}
			}
			draw->AddCircleFilled(center, radius, LerpColor(Overlay(12), c.accent, on));
			draw->AddCircle(center, radius, LerpColor(Overlay(60), c.accent, on), 0, 1.0f);
		}
	}

	bool BeginList(const char* id, ImVec2 size, int flags)
	{
		UpdatePalette();
		const Palette& c = Colors();
		ImGui::PushStyleColor(ImGuiCol_ChildBg, (flags & ListFlags_NoBackground) ? ImVec4(0.0f, 0.0f, 0.0f, 0.0f) : ImGui::ColorConvertU32ToFloat4(c.background));
		ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, S(Layout::Rounding));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(6.0f), S(6.0f)));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, S(Layout::Spacing)));
		const bool open = ImGui::BeginChild(id, size, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoScrollbar);

		frame = ListFrame();
		frame.memory = &memories[ImGui::GetID("##list")];
		frame.draw = ImGui::GetWindowDrawList();
		frame.content_x = ImGui::GetCursorScreenPos().x;
		frame.content_width = ImGui::GetContentRegionAvail().x;
		frame.origin_y = ImGui::GetCursorScreenPos().y;
		frame.focused = ImGui::IsWindowFocused();
		frame.mouse_moved = ImGui::GetIO().MouseDelta.x != 0.0f || ImGui::GetIO().MouseDelta.y != 0.0f;
		frame.fade_vertex = frame.draw->VtxBuffer.Size;
		frame.fade_alpha = next_fade_alpha;
		frame.fade_offset = next_fade_offset;
		frame.mouse_blocked = next_mouse_blocked || dropdown.open || !MouseUsable();
		if (frame.mouse_blocked)
			frame.mouse_moved = false;
		next_fade_alpha = 1.0f;
		next_fade_offset = 0.0f;
		next_mouse_blocked = false;

		ListMemory& memory = *frame.memory;
		if (next_selection >= 0)
		{
			memory.current = next_selection;
			memory.placed = false;
			memory.hint_alpha = 0.0f;
			memory.capture_id = 0;
			next_selection = -1;
		}
		if (suppress_activate && !ActivateDown())
			suppress_activate = false;

		if (frame.focused && memory.capture_id == 0 && !dropdown.open)
		{
			const int count = static_cast<int>(memory.selectable.size());
			int direction = 0;
			if (ActionPressed(ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, ImGuiKey_None))
				direction = 1;
			else if (ActionPressed(ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, ImGuiKey_None))
				direction = -1;
			if (direction != 0 && count > 0)
			{
				int next = memory.current;
				for (int i = 0; i < count; ++i)
				{
					next = (next + direction + count) % count;
					if (memory.selectable[next])
						break;
				}
				memory.current = next;
				frame.moved = true;
			}
			const bool boosted = ImGui::IsKeyDown(ImGuiKey_LeftShift) || ImGui::IsKeyDown(ImGuiKey_RightShift) ||
				ImGui::IsKeyDown(ImGuiKey_GamepadL1);
			const int boost = boosted ? 5 : 1;
			if (ActionPressed(ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight, ImGuiKey_None))
				frame.adjust = boost;
			else if (ActionPressed(ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft, ImGuiKey_None))
				frame.adjust = -boost;
			if (!suppress_activate)
			{
				frame.activate = ActionPressed(ImGuiKey_Enter, ImGuiKey_GamepadFaceDown, ImGuiKey_None, false) ||
					ActionPressed(ImGuiKey_KeypadEnter, ImGuiKey_None, ImGuiKey_None, false);
			}
		}

		frame.draw->ChannelsSplit(2);
		frame.draw->ChannelsSetCurrent(1);
		in_list = true;
		return open;
	}

	void EndList()
	{
		ListMemory& memory = *frame.memory;
		const int count = static_cast<int>(frame.selectable.size());
		if (count > 0)
		{
			memory.current = std::clamp(memory.current, 0, count - 1);
			if (!frame.selectable[memory.current])
			{
				int found = -1;
				for (int i = 0; i < count && found < 0; ++i)
					if (frame.selectable[(memory.current + i) % count])
						found = (memory.current + i) % count;
				memory.current = std::max(found, 0);
			}
		}
		memory.selectable = frame.selectable;

		last_info = ListInfo();
		last_info.rows = count;
		for (int i = 0; i < count; ++i)
		{
			if (!frame.selectable[i])
				continue;
			++last_info.total;
			if (i <= memory.current)
				last_info.current = last_info.total;
		}
		last_capturing = memory.capture_id != 0;

		if (frame.next_hint != HintKind::None)
		{
			memory.hint = frame.next_hint;
			memory.hint_text = frame.next_hint_text ? frame.next_hint_text : "";
			memory.hint_inset = Anim::Approach(memory.hint_inset, frame.next_hint_inset, kHintFadeSpeed, Dt());
		}
		memory.hint_alpha = Anim::Approach(memory.hint_alpha, frame.next_hint != HintKind::None ? 1.0f : 0.0f, kHintFadeSpeed, Dt());

		frame.draw->ChannelsSetCurrent(0);
		if (count > 0 && frame.selectable[memory.current])
		{
			const float target = frame.row_y[memory.current];
			if (!memory.placed)
			{
				memory.highlight_y = target;
				memory.highlight_velocity = 0.0f;
				memory.placed = true;
			}
			memory.highlight_y = Anim::SmoothDamp(memory.highlight_y, target, memory.highlight_velocity, kHighlightSmoothTime, Dt());

			const Palette& c = Colors();
			const float rounding = S(Layout::Rounding);
			const ImVec2 min(frame.content_x, frame.origin_y + memory.highlight_y);
			const ImVec2 max(min.x + frame.content_width, min.y + S(Layout::OptionHeight));
			frame.draw->AddRectFilled(min, max, Overlay(26), rounding);
			frame.draw->AddRectFilled(min, max, ScaleAlpha(c.accent, 0.08f), rounding);
			DrawRect(frame.draw, min, max, Overlay(40), rounding);
			DrawHint(min.x, min.y, frame.content_width, S(Layout::OptionHeight));
		}
		frame.draw->ChannelsMerge();

		if (frame.fade_alpha < 1.0f || frame.fade_offset != 0.0f)
		{
			for (int i = frame.fade_vertex; i < frame.draw->VtxBuffer.Size; ++i)
			{
				ImDrawVert& vertex = frame.draw->VtxBuffer[i];
				vertex.pos.y += frame.fade_offset;
				vertex.col = ScaleAlpha(vertex.col, frame.fade_alpha);
			}
		}

		ImGui::EndChild();
		ImGui::PopStyleVar(3);
		ImGui::PopStyleColor();
		in_list = false;
	}

	void SetNextListSelection(int row)
	{
		next_selection = std::max(row, 0);
	}

	void SetNextListFade(float alpha, float offset_y)
	{
		next_fade_alpha = std::clamp(alpha, 0.0f, 1.0f);
		next_fade_offset = offset_y;
	}

	void SetNextListMouseBlocked()
	{
		next_mouse_blocked = true;
	}

	ListInfo LastListInfo()
	{
		return last_info;
	}

	bool IsItemSelected()
	{
		return frame.last_selected;
	}

	bool IsCapturing()
	{
		return last_capturing;
	}

	InputDevice LastInputDevice()
	{
		return last_input;
	}

	void SetInputDevice(InputDevice device)
	{
		last_input = device;
	}

	void SuppressActivateUntilRelease()
	{
		suppress_activate = true;
	}

	bool Button(const char* label)
	{
		Row row = BeginRow(true);
		SetHint(row, HintKind::Select, 0.0f);
		DrawBackground(row);
		DrawLabel(row, label);
		EndRow();
		return row.activated;
	}

	bool SubMenu(const char* label)
	{
		Row row = BeginRow(true);
		const Palette& c = Colors();
		SetHint(row, HintKind::Select, ControlWidth() + S(kValueGap));
		DrawBackground(row);
		DrawLabel(row, label);

		const float active = std::max(row.select, row.hover);
		const float x = RowRight(row) - ControlWidth() * 0.5f + S(2.0f) * row.select;
		DrawChevron(frame.draw, x, Center(row).y, S(3.5f), false, LerpColor(c.text_disabled, c.accent, active), S(1.6f));
		EndRow();
		return row.activated;
	}

	bool Toggle(const char* label, bool* value, ToggleShape shape)
	{
		Row row = BeginRow(true);
		if (row.activated)
			*value = !*value;
		const float on = Anim::Smooth(ImGui::GetID("##toggle"), *value ? 1.0f : 0.0f, shape == ToggleShape::Orbit ? 9.0f : 14.0f);
		SetHint(row, HintKind::Select, ControlWidth(shape) + S(10.0f));
		DrawBackground(row);
		DrawLabel(row, label, on * 0.6f);
		DrawToggleControl(row, on, *value, shape);
		EndRow();
		return row.activated;
	}

	bool SliderFloat(const char* label, float* value, float min, float max, float step, const char* format, SliderShape shape)
	{
		Row row = BeginRow(true);
		ListMemory& memory = *frame.memory;
		const Palette& c = Colors();
		ImDrawList* draw = frame.draw;
		const float before = *value;

		char value_text[64];
		std::snprintf(value_text, sizeof(value_text), format, *value);
		const float value_size = FontSize() * kValueScale;
		const ImVec2 text_size = TextSize(value_text, value_size);
		const float chevron = S(3.5f);
		const float gap = S(8.0f);

		float right = RowRight(row);
		float value_width = text_size.x;
		float value_x = right - text_size.x;
		float control_left = value_x;
		float left_chevron_x = 0.0f;
		float right_chevron_x = 0.0f;
		if (shape == SliderShape::Ring)
		{
			right -= S(8.0f * 2.0f) + S(kValueGap);
			value_x = right - text_size.x;
			control_left = value_x;
		}
		else if (shape == SliderShape::Chevron)
		{
			right -= ControlWidth() + S(kValueGap);
			value_width = std::max(text_size.x, S(52.0f));
			right_chevron_x = right - chevron * 0.5f;
			value_x = right - chevron - gap - value_width;
			left_chevron_x = value_x - gap - chevron * 0.5f;
			control_left = value_x - gap - chevron;
			const float extra = ControlWidth() + S(kValueGap);
			value_width += extra;
			right += extra;
			right_chevron_x += extra;
		}
		const float track_x = row.min.x + S(Layout::Padding);
		const float track_width = row.width - S(Layout::Padding) * 2.0f;
		const float track_y = row.max.y - S(5.0f);

		if (row.selected && frame.adjust != 0)
			*value = Snap(*value + step * frame.adjust, min, max, step);

		const float mouse_x = ImGui::GetIO().MousePos.x;
		if (ImGui::IsItemActivated() && mouse_x < control_left - S(kValueGap))
			memory.drag_id = row.id;
		if (memory.drag_id == row.id)
		{
			if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
				*value = Snap(min + std::clamp((mouse_x - track_x) / std::max(1.0f, track_width), 0.0f, 1.0f) * (max - min), min, max, step);
			else
				memory.drag_id = 0;
		}
		if (row.clicked && shape == SliderShape::Chevron && memory.drag_id == 0)
		{
			if (std::fabs(mouse_x - left_chevron_x) < chevron * 3.0f)
				*value = Snap(*value - step, min, max, step);
			else if (std::fabs(mouse_x - right_chevron_x) < chevron * 3.0f)
				*value = Snap(*value + step, min, max, step);
		}

		const float target = max > min ? std::clamp((*value - min) / (max - min), 0.0f, 1.0f) : 0.0f;
		const float fill = Anim::Smooth(ImGui::GetID("##fill"), target, 18.0f);
		SetHint(row, HintKind::Adjust, RowRight(row) - control_left + (shape == SliderShape::Chevron ? 0.0f : S(kValueGap)));

		DrawBackground(row);
		DrawLabel(row, label);

		const float cy = Center(row).y;
		const float active = std::max(row.select, row.hover);
		const ImU32 text_color = LerpColor(c.text_soft, c.text, active);
		if (shape == SliderShape::Chevron)
		{
			const float top = cy - text_size.y * 0.5f;
			Text(draw, ImVec2(value_x, top), text_color, value_text, value_size);
			const float line_y = top + text_size.y + S(3.0f);
			const float line_h = S(2.0f);
			draw->AddRectFilled(ImVec2(value_x, line_y), ImVec2(value_x + value_width, line_y + line_h), Overlay(28), line_h * 0.5f);
			if (value_width * fill > 0.5f)
				draw->AddRectFilled(ImVec2(value_x, line_y), ImVec2(value_x + value_width * fill, line_y + line_h), c.accent, line_h * 0.5f);
			if (active > 0.01f)
			{
				const ImU32 chevron_color = ScaleAlpha(c.text_disabled, active);
				DrawChevron(draw, left_chevron_x, cy, chevron, true, chevron_color, S(1.4f));
				DrawChevron(draw, right_chevron_x, cy, chevron, false, chevron_color, S(1.4f));
			}
		}
		else
		{
			Text(draw, ImVec2(value_x, cy - text_size.y * 0.5f), text_color, value_text, value_size);
			if (shape == SliderShape::Ring)
			{
				const float radius = S(8.0f);
				const ImVec2 center(RowRight(row) - radius, cy);
				const float top_angle = -kPi * 0.5f;
				draw->AddCircle(center, radius, Overlay(30), 0, S(1.8f));
				if (fill > 0.001f)
				{
					draw->PathArcTo(center, radius, top_angle, top_angle + fill * kPi * 2.0f, 32);
					draw->PathStroke(c.accent, S(1.8f));
				}
			}
			else
			{
				const float height = S(2.0f);
				const float y = track_y - height * 0.5f;
				draw->AddRectFilled(ImVec2(track_x, y), ImVec2(track_x + track_width, y + height), Overlay(28), height * 0.5f);
				if (track_width * fill > 0.5f)
					draw->AddRectFilled(ImVec2(track_x, y), ImVec2(track_x + track_width * fill, y + height), c.accent, height * 0.5f);
				draw->AddCircleFilled(ImVec2(track_x + track_width * fill, track_y), S(2.5f + row.select), c.accent);
			}
		}

		EndRow();
		return *value != before;
	}

	bool SliderInt(const char* label, int* value, int min, int max, SliderShape shape)
	{
		float v = static_cast<float>(*value);
		const bool changed = SliderFloat(label, &v, static_cast<float>(min), static_cast<float>(max), 1.0f, "%.0f", shape);
		*value = static_cast<int>(std::lround(v));
		return changed;
	}

	bool Selector(const char* label, int* value, const char* const items[], int count)
	{
		Row row = BeginRow(true);
		const Palette& c = Colors();
		ImDrawList* draw = frame.draw;
		const int before = *value;
		if (count <= 0)
		{
			DrawBackground(row);
			DrawLabel(row, label);
			EndRow();
			return false;
		}

		// At least as wide as a Chevron slider's value, so their chevrons line up.
		const float value_size = FontSize() * kValueScale;
		float items_width = 0.0f;
		for (int i = 0; i < count; ++i)
			items_width = std::max(items_width, TextSize(items[i], value_size).x);
		const float chevron = S(3.5f);
		const float gap = S(8.0f);
		const float right_chevron_x = RowRight(row) - chevron * 0.5f;
		const float value_right = RowRight(row) - chevron - gap;
		const float value_width = std::max(items_width, S(52.0f) + ControlWidth() + S(kValueGap));
		const float value_x = value_right - value_width;
		const float left_chevron_x = value_x - gap - chevron * 0.5f;
		const float control_left = value_x - gap - chevron;

		const auto step = [&](int direction) { *value = ((*value + direction) % count + count) % count; };
		*value = std::clamp(*value, 0, count - 1);
		if (row.selected && frame.adjust != 0)
			step(frame.adjust > 0 ? 1 : -1);
		else if (row.clicked)
			step(ImGui::GetIO().MousePos.x < value_x + value_width * 0.5f && ImGui::GetIO().MousePos.x > control_left - chevron * 3.0f ? -1 : 1);
		else if (row.activated)
			step(1);

		SetHint(row, HintKind::Pick, RowRight(row) - control_left);
		DrawBackground(row);
		DrawLabel(row, label);

		const float cy = Center(row).y;
		const float active = std::max(row.select, row.hover);
		const char* text = items[*value];
		const ImVec2 text_size = TextSize(text, value_size);
		const float top = cy - text_size.y * 0.5f;
		Text(draw, ImVec2(value_x + (value_width - text_size.x) * 0.5f, top), LerpColor(c.text_soft, c.text, active), text, value_size);

		const float dot = S(1.6f);
		const float spacing = S(7.0f);
		const float dots_x = value_x + value_width * 0.5f - spacing * (count - 1) * 0.5f;
		const float dots_y = top + text_size.y + S(4.0f);
		for (int i = 0; i < count; ++i)
		{
			const float chosen = Anim::Smooth(ImGui::GetID(i), i == *value ? 1.0f : 0.0f, 16.0f);
			draw->AddCircleFilled(ImVec2(dots_x + spacing * i, dots_y), dot + S(0.6f) * chosen, LerpColor(Overlay(45), c.accent, chosen));
		}
		if (active > 0.01f)
		{
			const ImU32 chevron_color = ScaleAlpha(c.text_disabled, active);
			DrawChevron(draw, left_chevron_x, cy, chevron, true, chevron_color, S(1.4f));
			DrawChevron(draw, right_chevron_x, cy, chevron, false, chevron_color, S(1.4f));
		}
		EndRow();
		return *value != before;
	}

	bool Dropdown(const char* label, int* value, const char* const items[], int count, const char* const tips[], int flags)
	{
		Row row = BeginRow(true);
		const Palette& c = Colors();
		ImDrawList* draw = frame.draw;
		const int before = *value;
		if (count <= 0)
		{
			DrawBackground(row);
			DrawLabel(row, label);
			EndRow();
			return false;
		}

		const bool mine = dropdown.owner == row.id;
		if (mine && dropdown.has_result)
		{
			*value = dropdown.result;
			dropdown.has_result = false;
		}
		*value = std::clamp(*value, 0, count - 1);
		const bool open = mine && dropdown.open;
		if (open && dropdown.preview)
			*value = std::clamp(dropdown.current, 0, count - 1);

		if (!open)
		{
			if (row.selected && frame.adjust != 0)
				*value = ((*value + (frame.adjust > 0 ? 1 : -1)) % count + count) % count;
			else if (row.activated)
				OpenDropdown(row.id, label, *value, items, count, tips, flags);
		}

		const float value_size = FontSize() * kValueScale;
		const char* text = items[*value];
		const ImVec2 text_size = TextSize(text, value_size);
		const float arrow_x = RowRight(row) - ControlWidth() * 0.5f;
		const float value_x = RowRight(row) - ControlWidth() - S(kValueGap) - text_size.x;
		SetHint(row, open ? HintKind::None : HintKind::Select, RowRight(row) - value_x + S(kValueGap));
		DrawBackground(row);
		DrawLabel(row, label);

		const float cy = Center(row).y;
		const float active = std::max(row.select, row.hover);
		const float turn = Anim::Smooth(ImGui::GetID("##open"), mine && dropdown.open ? 1.0f : 0.0f, 14.0f);
		Text(draw, ImVec2(value_x, cy - text_size.y * 0.5f), LerpColor(c.text_soft, c.text, active), text, value_size);
		DrawArrow(draw, arrow_x, cy, S(3.5f), turn, LerpColor(c.text_disabled, c.accent, std::max(active, turn)), S(1.6f));
		EndRow();
		return *value != before;
	}

	void DrawDropdown(ImVec2 menu_min, ImVec2 menu_max)
	{
		DropdownState& d = dropdown;
		const float dt = Dt();
		d.alpha = Anim::Approach(d.alpha, d.open ? 1.0f : 0.0f, kDropdownFadeSpeed, dt);
		const int count = static_cast<int>(d.items.size());
		if (d.open && count == 0)
			FinishDropdown(false);
		if (d.alpha < 0.01f || count == 0)
			return;

		const Palette& c = Colors();
		ImGuiIO& io = ImGui::GetIO();
		ImDrawList* draw = ImGui::GetForegroundDrawList();
		const float alpha = d.alpha;
		const float rounding = S(Layout::Rounding);
		const float text_inset = S(Layout::Padding);

		const float pad = S(kDropdownPadding);
		const float item_height = S(kDropdownItemHeight);
		const float header_height = S(kDropdownHeaderHeight);
		const float label_size = FontSize();
		const float item_size = FontSize() * kValueScale;
		const float small_size = FontSize() * 0.85f;
		const int visible = std::min(count, kDropdownVisible);
		const bool scrolls = count > visible;
		const float check_width = TextSize(ICON_FA_CHECK, item_size).x;
		const float bar_room = scrolls ? S(8.0f) : 0.0f;
		float content = TextSize(d.label.c_str(), label_size).x + S(56.0f);
		for (const std::string& item : d.items)
			content = std::max(content, TextSize(item.c_str(), item_size).x + text_inset * 3.0f + check_width + bar_room);
		const float menu_width = menu_max.x - menu_min.x;
		const float width = std::floor(std::clamp(content + pad * 2.0f, std::min(S(kDropdownMinWidth), menu_width), menu_width));
		const float inner = width - pad * 2.0f;
		const float item_width = inner - bar_room;

		bool has_tips = false;
		for (const std::string& tip : d.tips)
			has_tips |= !tip.empty();
		const float tip_wrap = inner - text_inset * 2.0f;
		if (has_tips && (d.tip_height < 0.0f || d.tip_width != tip_wrap))
		{
			d.tip_height = 0.0f;
			for (const std::string& tip : d.tips)
				d.tip_height = std::max(d.tip_height, ImGui::GetFont()->CalcTextSizeA(small_size, FLT_MAX, tip_wrap, tip.c_str()).y);
			d.tip_width = tip_wrap;
		}
		const float tip_gap = S(9.0f);
		const float tip_area = has_tips ? tip_gap + d.tip_height : 0.0f;
		const float height = pad + header_height + visible * item_height + tip_area + pad;

		const float margin = 8.0f;
		ImVec2 min(std::round((menu_min.x + menu_max.x - width) * 0.5f), std::round((menu_min.y + menu_max.y - height) * 0.5f));
		min.x = std::clamp(min.x, margin, std::max(margin, io.DisplaySize.x - margin - width));
		min.y = std::clamp(min.y, margin, std::max(margin, io.DisplaySize.y - margin - height));
		min.y += std::round((1.0f - alpha) * S(6.0f));
		const ImVec2 max(min.x + width, min.y + height);
		const float list_x = min.x + pad;
		const float list_y = min.y + pad + header_height;
		const float list_bottom = list_y + visible * item_height;

		// Skip the opening frame so the press that opened it doesn't also pick.
		if (d.open && ImGui::GetFrameCount() > d.opened_frame)
		{
			if (ActionPressed(ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, ImGuiKey_None))
				d.current = (d.current + 1) % count;
			else if (ActionPressed(ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, ImGuiKey_None))
				d.current = (d.current + count - 1) % count;

			int hovered = -1;
			bool inside = false;
			if (MouseUsable())
			{
				const ImVec2 mouse = io.MousePos;
				inside = mouse.x >= min.x && mouse.x < max.x && mouse.y >= min.y && mouse.y < max.y;
				if (mouse.x >= list_x && mouse.x < list_x + item_width && mouse.y >= list_y && mouse.y < list_bottom)
					hovered = std::clamp(static_cast<int>(std::floor((mouse.y - list_y) / item_height + d.scroll + 0.0001f)), 0, count - 1);
				if (hovered >= 0 && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f))
				{
					d.current = hovered;
					last_input = Input::Mouse;
				}
				if (inside && io.MouseWheel != 0.0f)
					d.current = std::clamp(d.current + (io.MouseWheel > 0.0f ? -1 : 1), 0, count - 1);
			}

			if (MouseUsable() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			{
				last_input = Input::Mouse;
				if (hovered >= 0)
				{
					d.current = hovered;
					FinishDropdown(true);
				}
				else if (!inside)
				{
					FinishDropdown(false);
				}
			}
			else if (ActionPressed(ImGuiKey_Enter, ImGuiKey_GamepadFaceDown, ImGuiKey_None, false) ||
				ActionPressed(ImGuiKey_KeypadEnter, ImGuiKey_None, ImGuiKey_None, false))
			{
				FinishDropdown(true);
			}
			else if (ActionPressed(ImGuiKey_Backspace, ImGuiKey_GamepadFaceRight, ImGuiKey_None, false))
			{
				FinishDropdown(false);
			}
		}

		if (!d.placed)
			d.first = std::clamp(d.current - visible / 2, 0, count - visible);
		if (d.current < d.first)
			d.first = d.current;
		else if (d.current >= d.first + visible)
			d.first = d.current - visible + 1;
		d.first = std::clamp(d.first, 0, count - visible);
		if (!d.placed)
		{
			d.scroll = static_cast<float>(d.first);
			d.highlight = static_cast<float>(d.current);
			d.highlight_velocity = 0.0f;
			d.placed = true;
		}
		d.scroll = Anim::Approach(d.scroll, static_cast<float>(d.first), 18.0f, dt);
		d.highlight = Anim::SmoothDamp(d.highlight, static_cast<float>(d.current), d.highlight_velocity, kHighlightSmoothTime, dt);
		const auto fade = [alpha](ImU32 color) { return ScaleAlpha(color, alpha); };

		draw->AddRectFilled(menu_min, menu_max, IM_COL32(0, 0, 0, static_cast<int>(90.0f * alpha)), rounding);
		draw->AddRectFilled(ImVec2(min.x, min.y + S(3.0f)), ImVec2(max.x, max.y + S(3.0f)), IM_COL32(0, 0, 0, static_cast<int>(70.0f * alpha)), rounding);
		draw->AddRectFilled(min, max, fade(c.background), rounding);
		draw->AddRectFilled(min, max, Overlay(static_cast<int>(6.0f * alpha)), rounding);
		DrawRect(draw, min, max, fade(c.border), rounding);

		const float header_y = min.y + pad;
		const ImVec2 label_extent = TextSize(d.label.c_str(), label_size);
		Text(draw, ImVec2(list_x + text_inset, header_y + (header_height - label_extent.y) * 0.5f - S(2.0f)), fade(c.text), d.label.c_str(), label_size);
		char position[32];
		std::snprintf(position, sizeof(position), "%d / %d", d.current + 1, count);
		const ImVec2 position_extent = TextSize(position, small_size);
		Text(draw, ImVec2(list_x + inner - text_inset - position_extent.x, header_y + (header_height - position_extent.y) * 0.5f - S(2.0f)),
			fade(c.text_disabled), position, small_size);
		draw->AddLine(ImVec2(list_x, list_y - S(4.0f)), ImVec2(list_x + inner, list_y - S(4.0f)), ScaleAlpha(c.border, 0.6f * alpha));

		draw->PushClipRect(ImVec2(list_x, list_y), ImVec2(list_x + inner, list_bottom), true);
		const float highlight_y = list_y + (d.highlight - d.scroll) * item_height;
		const ImVec2 highlight_min(list_x, highlight_y);
		const ImVec2 highlight_max(list_x + item_width, highlight_y + item_height);
		draw->AddRectFilled(highlight_min, highlight_max, Overlay(static_cast<int>(26.0f * alpha)), rounding);
		draw->AddRectFilled(highlight_min, highlight_max, ScaleAlpha(c.accent, 0.08f * alpha), rounding);
		DrawRect(draw, highlight_min, highlight_max, Overlay(static_cast<int>(40.0f * alpha)), rounding);
		const int from = std::max(0, static_cast<int>(std::floor(d.scroll)));
		const int to = std::min(count, static_cast<int>(std::ceil(d.scroll)) + visible + 1);
		for (int i = from; i < to; ++i)
		{
			const float y = list_y + (static_cast<float>(i) - d.scroll) * item_height;
			const float lit = std::clamp(1.0f - std::fabs(d.highlight - static_cast<float>(i)), 0.0f, 1.0f);
			const char* item = d.items[i].c_str();
			const ImVec2 extent = TextSize(item, item_size);
			Text(draw, ImVec2(list_x + text_inset + S(4.0f) * lit, y + (item_height - extent.y) * 0.5f), fade(LerpColor(c.text_soft, c.text, lit)), item, item_size);
			if (i == d.chosen)
			{
				const ImVec2 check = TextSize(ICON_FA_CHECK, item_size);
				Text(draw, ImVec2(list_x + item_width - text_inset - check.x, y + (item_height - check.y) * 0.5f), fade(c.accent), ICON_FA_CHECK, item_size);
			}
		}
		draw->PopClipRect();

		if (scrolls)
		{
			const float bar_width = S(3.0f);
			const float bar_x = list_x + inner - bar_width;
			const float track = list_bottom - list_y;
			const float thumb = std::max(track * static_cast<float>(visible) / static_cast<float>(count), S(16.0f));
			const float thumb_y = list_y + (track - thumb) * std::clamp(d.scroll / static_cast<float>(count - visible), 0.0f, 1.0f);
			draw->AddRectFilled(ImVec2(bar_x, list_y), ImVec2(bar_x + bar_width, list_bottom), Overlay(static_cast<int>(14.0f * alpha)), bar_width * 0.5f);
			draw->AddRectFilled(ImVec2(bar_x, thumb_y), ImVec2(bar_x + bar_width, thumb_y + thumb), ScaleAlpha(c.text_disabled, 0.8f * alpha), bar_width * 0.5f);
		}

		if (has_tips)
		{
			draw->AddLine(ImVec2(list_x, list_bottom + S(4.0f)), ImVec2(list_x + inner, list_bottom + S(4.0f)), ScaleAlpha(c.border, 0.6f * alpha));
			const std::string& tip = d.tips[std::clamp(d.current, 0, static_cast<int>(d.tips.size()) - 1)];
			draw->AddText(ImGui::GetFont(), small_size, ImVec2(list_x + text_inset, list_bottom + tip_gap), fade(c.text_disabled), tip.c_str(), nullptr, tip_wrap);
		}
	}

	bool IsDropdownOpen()
	{
		return dropdown.open;
	}

	void CloseDropdown()
	{
		FinishDropdown(false);
	}

	void Break(const char* text, Align align)
	{
		Row row = BeginRow(false);
		const Palette& c = Colors();
		ImDrawList* draw = frame.draw;
		const float left = row.min.x + S(Layout::Padding);
		const float right = row.max.x - S(Layout::Padding);
		const float size = FontSize() * 0.85f;
		const float cy = Center(row).y + S(3.0f);
		const ImU32 line = ScaleAlpha(c.border, 0.5f);
		const float gap = S(8.0f);

		if (!text || !*text)
		{
			draw->AddLine(ImVec2(left, cy), ImVec2(right, cy), line);
			EndRow();
			return;
		}

		const ImVec2 text_size = TextSize(text, size);
		float x = left;
		if (align == Align::Center)
			x = left + (right - left - text_size.x) * 0.5f;
		else if (align == Align::Right)
			x = right - text_size.x;
		Text(draw, ImVec2(x, cy - text_size.y * 0.5f), c.text_disabled, text, size);
		if (align != Align::Left && x - gap > left)
			draw->AddLine(ImVec2(left, cy), ImVec2(x - gap, cy), line);
		if (align != Align::Right && x + text_size.x + gap < right)
			draw->AddLine(ImVec2(x + text_size.x + gap, cy), ImVec2(right, cy), line);
		EndRow();
	}

	float KeycapsWidth(ImGuiKeyChord chord)
	{
		const char* names[5];
		const int count = KeycapNames(chord, names);
		const float size = FontSize() * 0.8f;
		float total = 0.0f;
		for (int i = 0; i < count; ++i)
			total += TextSize(names[i], size).x + S(5.0f) * 2.0f + (i > 0 ? S(4.0f) : 0.0f);
		return total;
	}

	void DrawKeycaps(ImDrawList* draw, ImGuiKeyChord chord, float right, float center_y, ImU32 border, ImU32 text)
	{
		const char* names[5];
		const int count = KeycapNames(chord, names);
		const float size = FontSize() * 0.8f;
		const float pad_x = S(5.0f);
		const float pad_y = S(2.0f);
		const float box_h = TextSize("Ag", size).y + pad_y * 2.0f;
		float x = right - KeycapsWidth(chord);
		for (int i = 0; i < count; ++i)
		{
			const ImVec2 name_size = TextSize(names[i], size);
			const float width = name_size.x + pad_x * 2.0f;
			DrawRect(draw, ImVec2(x, center_y - box_h * 0.5f), ImVec2(x + width, center_y + box_h * 0.5f), border, S(4.0f));
			Et::Text(draw, ImVec2(x + pad_x, center_y - name_size.y * 0.5f), text, names[i], size);
			x += width + S(4.0f);
		}
	}

	bool KeyBind(const char* label, ImGuiKeyChord* chord)
	{
		Row row = BeginRow(true);
		ListMemory& memory = *frame.memory;
		const Palette& c = Colors();
		bool changed = false;

		bool capturing = memory.capture_id == row.id;
		if (capturing && !row.selected)
		{
			memory.capture_id = 0;
			capturing = false;
		}
		else if (capturing && ImGui::GetFrameCount() > memory.capture_frame)
		{
			if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false))
			{
				memory.capture_id = 0;
			}
			else if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false))
			{
				*chord = ImGuiKey_None;
				changed = true;
				memory.capture_id = 0;
			}
			else
			{
				for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k)
				{
					const ImGuiKey key = static_cast<ImGuiKey>(k);
					if (IsUnbindable(key) || !ImGui::IsKeyPressed(key, false))
						continue;
					*chord = key | ImGui::GetIO().KeyMods;
					changed = true;
					memory.capture_id = 0;
					break;
				}
			}
		}
		else if (!capturing && row.activated && memory.capture_id == 0)
		{
			memory.capture_id = row.id;
			memory.capture_frame = ImGui::GetFrameCount();
		}
		capturing = memory.capture_id == row.id;

		const float row_right = RowRight(row);
		const float value_right = row_right - ControlWidth() - S(kValueGap);
		const float cy = Center(row).y;
		const float value_size = FontSize() * kValueScale;
		const ImGuiKeyChord held = capturing ? static_cast<ImGuiKeyChord>(ImGui::GetIO().KeyMods) : *chord;
		const char* status = "Press a key, Del clears";
		const char* none = "None";
		const float value_width = held != 0 ? KeycapsWidth(held) : TextSize(capturing ? status : none, value_size).x;

		if (!capturing)
			SetHint(row, HintKind::Select, row_right - (value_right - value_width) + S(kValueGap));

		DrawBackground(row);
		DrawLabel(row, label);
		const float active = std::max(row.select, row.hover);
		if (held != 0)
		{
			DrawKeycaps(frame.draw, held, value_right, cy, capturing ? c.accent : c.border, LerpColor(c.text_soft, c.text, active));
		}
		else
		{
			const float pulse = 0.55f + 0.45f * ((std::sin(static_cast<float>(ImGui::GetTime()) * 6.0f) + 1.0f) * 0.5f);
			const char* message = capturing ? status : none;
			const ImVec2 size = TextSize(message, value_size);
			Text(frame.draw, ImVec2(value_right - size.x, cy - size.y * 0.5f), capturing ? ScaleAlpha(c.accent, pulse) : c.text_disabled, message, value_size);
		}
		DrawControlIcon(row, ICON_FA_KEYBOARD, capturing ? c.accent : LerpColor(c.text_disabled, c.text, active * 0.6f), 0.75f);
		EndRow();
		return changed;
	}

	bool HoldButton(const char* label, float hold_seconds)
	{
		Row row = BeginRow(true);
		ListMemory& memory = *frame.memory;
		const bool keyboard_down = frame.focused && !suppress_activate && ActivateDown();
		const bool down = row.selected && (keyboard_down || (row.held && ImGui::IsMouseDown(ImGuiMouseButton_Left)));
		bool fired = false;

		if (!down && memory.hold_id == row.id)
			memory.hold_latched = false;
		if (down && !memory.hold_latched && (memory.hold_id == row.id || memory.hold_progress <= 0.0f))
		{
			memory.hold_id = row.id;
			memory.hold_progress += Dt() / std::max(0.05f, hold_seconds);
			if (memory.hold_progress >= 1.0f)
			{
				memory.hold_progress = 1.0f;
				memory.hold_latched = true;
				fired = true;
			}
		}
		else if (memory.hold_id == row.id)
		{
			memory.hold_progress = std::max(0.0f, memory.hold_progress - Dt() * 3.0f);
			if (memory.hold_progress <= 0.0f && !memory.hold_latched)
				memory.hold_id = 0;
		}

		SetHint(row, HintKind::Hold, 0.0f);
		DrawBackground(row);
		const float progress = memory.hold_id == row.id ? memory.hold_progress : 0.0f;
		if (progress > 0.001f)
		{
			frame.draw->PushClipRect(row.min, ImVec2(row.min.x + row.width * progress, row.max.y), true);
			frame.draw->AddRectFilled(row.min, row.max, IM_COL32(220, 72, 72, 70), S(Layout::Rounding));
			frame.draw->PopClipRect();
		}
		DrawLabel(row, label);
		EndRow();
		return fired;
	}

	void Meter(const char* label, float value, float min, float max, const char* format)
	{
		Row row = BeginRow(true);
		const Palette& c = Colors();
		const float target = max > min ? std::clamp((value - min) / (max - min), 0.0f, 1.0f) : 0.0f;
		const float fill = Anim::Smooth(ImGui::GetID("##meter"), target, 12.0f);

		char value_text[64];
		std::snprintf(value_text, sizeof(value_text), format, value);
		const float value_size = FontSize() * kValueScale;
		const float width = S(84.0f);
		const float height = S(5.0f);
		const float bar_x = RowRight(row) - width;
		const ImVec2 text_size = TextSize(value_text, value_size);
		const float cy = Center(row).y;

		DrawBackground(row);
		DrawLabel(row, label);
		Text(frame.draw, ImVec2(bar_x - S(kValueGap) - text_size.x, cy - text_size.y * 0.5f), LerpColor(c.text_soft, c.text, std::max(row.select, row.hover)),
			value_text, value_size);

		constexpr int segments = 10;
		const float gap = S(2.0f);
		const float segment_width = (width - gap * (segments - 1)) / segments;
		const float bar_y = cy - height * 0.5f;
		for (int i = 0; i < segments; ++i)
		{
			const float x = bar_x + i * (segment_width + gap);
			frame.draw->AddRectFilled(ImVec2(x, bar_y), ImVec2(x + segment_width, bar_y + height), Overlay(26), S(1.5f));
			const float amount = std::clamp(fill * segments - i, 0.0f, 1.0f);
			if (amount > 0.01f)
				frame.draw->AddRectFilled(ImVec2(x, bar_y), ImVec2(x + segment_width * amount, bar_y + height), c.accent, S(1.5f));
		}
		EndRow();
	}

	bool LevelPips(const char* label, int* level, int max_level, bool locked)
	{
		Row row = BeginRow(true);
		const Palette& c = Colors();
		max_level = std::max(1, max_level);
		const int before = *level;
		if (!locked)
		{
			if (row.activated)
				*level = *level >= max_level ? 0 : *level + 1;
			if (row.selected && frame.adjust != 0)
				*level += frame.adjust > 0 ? 1 : -1;
		}
		*level = std::clamp(*level, 0, max_level);

		const float radius = S(3.5f);
		const float gap = S(6.0f);
		const float pips_width = max_level * radius * 2.0f + (max_level - 1) * gap;
		const float row_right = RowRight(row);
		const float pips_x = row_right - ControlWidth() - S(kValueGap) - pips_width;
		SetHint(row, locked ? HintKind::Text : HintKind::Select, row_right - pips_x + S(kValueGap), locked ? "Locked" : nullptr);

		DrawBackground(row);
		DrawLabel(row, label, !locked && *level > 0 ? 0.5f : 0.0f);
		const float alpha = locked ? 0.4f : 1.0f;
		const ImU32 accent = ScaleAlpha(c.accent, alpha);
		const ImU32 empty = ScaleAlpha(Overlay(70), alpha);
		const float cy = Center(row).y;
		for (int i = 0; i < max_level; ++i)
		{
			const ImVec2 center(pips_x + radius + i * (radius * 2.0f + gap), cy);
			const float filled = Anim::Smooth(ImGui::GetID(i), i < *level ? 1.0f : 0.0f, 16.0f);
			frame.draw->AddCircle(center, radius, LerpColor(empty, accent, filled), 0, S(1.2f));
			if (filled > 0.01f)
				frame.draw->AddCircleFilled(center, radius * filled, accent);
		}
		if (locked)
			DrawControlIcon(row, ICON_FA_LOCK, c.text_disabled, 0.62f);
		EndRow();
		return *level != before;
	}

	bool Radio(const char* label, int* value, int option)
	{
		Row row = BeginRow(true);
		const Palette& c = Colors();
		bool changed = false;
		if (row.activated && *value != option)
		{
			*value = option;
			changed = true;
		}
		const bool chosen = *value == option;
		const float on = Anim::Smooth(ImGui::GetID("##radio"), chosen ? 1.0f : 0.0f, 14.0f);
		SetHint(row, chosen ? HintKind::None : HintKind::Select, ControlWidth());
		DrawBackground(row);
		DrawLabel(row, label, on * 0.6f);
		if (on >= 0.01f)
		{
			const float scale = 0.62f * (0.6f + 0.4f * Anim::EaseOutCubic(on));
			DrawControlIcon(row, ICON_FA_CHECK, ScaleAlpha(c.accent, on), scale);
		}
		EndRow();
		return changed;
	}

	void ValueRow(const char* label, const char* value)
	{
		Row row = BeginRow(true);
		const Palette& c = Colors();
		DrawBackground(row);
		DrawLabel(row, label);
		const float size = FontSize() * kValueScale;
		const ImVec2 text_size = TextSize(value, size);
		Text(frame.draw, ImVec2(RowRight(row) - text_size.x, Center(row).y - text_size.y * 0.5f), LerpColor(c.text_disabled, c.text_soft, std::max(row.select, row.hover)),
			value, size);
		EndRow();
	}

}
