#include "Common.hpp"

#include "Utils/Keys/Keys.hpp"

#include <Xinput.h>

namespace Keys {

	struct KeyPair {
		ImGuiKey key;
		int vk;
	};

	static constexpr KeyPair kNamed[] = {
		{ImGuiKey_Tab, VK_TAB},
		{ImGuiKey_LeftArrow, VK_LEFT},
		{ImGuiKey_RightArrow, VK_RIGHT},
		{ImGuiKey_UpArrow, VK_UP},
		{ImGuiKey_DownArrow, VK_DOWN},
		{ImGuiKey_PageUp, VK_PRIOR},
		{ImGuiKey_PageDown, VK_NEXT},
		{ImGuiKey_Home, VK_HOME},
		{ImGuiKey_End, VK_END},
		{ImGuiKey_Insert, VK_INSERT},
		{ImGuiKey_Delete, VK_DELETE},
		{ImGuiKey_Backspace, VK_BACK},
		{ImGuiKey_Space, VK_SPACE},
		{ImGuiKey_Enter, VK_RETURN},
		{ImGuiKey_Escape, VK_ESCAPE},
		{ImGuiKey_LeftCtrl, VK_LCONTROL},
		{ImGuiKey_LeftShift, VK_LSHIFT},
		{ImGuiKey_LeftAlt, VK_LMENU},
		{ImGuiKey_RightCtrl, VK_RCONTROL},
		{ImGuiKey_RightShift, VK_RSHIFT},
		{ImGuiKey_RightAlt, VK_RMENU},
		{ImGuiKey_Apostrophe, VK_OEM_7},
		{ImGuiKey_Comma, VK_OEM_COMMA},
		{ImGuiKey_Minus, VK_OEM_MINUS},
		{ImGuiKey_Period, VK_OEM_PERIOD},
		{ImGuiKey_Slash, VK_OEM_2},
		{ImGuiKey_Semicolon, VK_OEM_1},
		{ImGuiKey_Equal, VK_OEM_PLUS},
		{ImGuiKey_LeftBracket, VK_OEM_4},
		{ImGuiKey_Backslash, VK_OEM_5},
		{ImGuiKey_RightBracket, VK_OEM_6},
		{ImGuiKey_GraveAccent, VK_OEM_3},
		{ImGuiKey_CapsLock, VK_CAPITAL},
		{ImGuiKey_ScrollLock, VK_SCROLL},
		{ImGuiKey_NumLock, VK_NUMLOCK},
		{ImGuiKey_PrintScreen, VK_SNAPSHOT},
		{ImGuiKey_Pause, VK_PAUSE},
		{ImGuiKey_KeypadDecimal, VK_DECIMAL},
		{ImGuiKey_KeypadDivide, VK_DIVIDE},
		{ImGuiKey_KeypadMultiply, VK_MULTIPLY},
		{ImGuiKey_KeypadSubtract, VK_SUBTRACT},
		{ImGuiKey_KeypadAdd, VK_ADD},
		{ImGuiKey_MouseLeft, VK_LBUTTON},
		{ImGuiKey_MouseRight, VK_RBUTTON},
		{ImGuiKey_MouseMiddle, VK_MBUTTON},
		{ImGuiKey_MouseX1, VK_XBUTTON1},
		{ImGuiKey_MouseX2, VK_XBUTTON2},
	};

	static bool IsDown(int vk)
	{
		return vk != 0 && (GetAsyncKeyState(vk) & 0x8000) != 0;
	}

	using XInputGetStateFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);

	static constexpr ULONGLONG kPadScanIntervalMs = 2000; // XInputGetState on an empty slot is slow
	static constexpr float kStickPress = 0.5f;

	struct PadButton {
		ImGuiKey key;
		WORD mask;
	};

	static constexpr PadButton kPadButtons[] = {
		{ImGuiKey_GamepadStart, XINPUT_GAMEPAD_START},
		{ImGuiKey_GamepadBack, XINPUT_GAMEPAD_BACK},
		{ImGuiKey_GamepadFaceDown, XINPUT_GAMEPAD_A},
		{ImGuiKey_GamepadFaceRight, XINPUT_GAMEPAD_B},
		{ImGuiKey_GamepadFaceLeft, XINPUT_GAMEPAD_X},
		{ImGuiKey_GamepadFaceUp, XINPUT_GAMEPAD_Y},
		{ImGuiKey_GamepadDpadUp, XINPUT_GAMEPAD_DPAD_UP},
		{ImGuiKey_GamepadDpadDown, XINPUT_GAMEPAD_DPAD_DOWN},
		{ImGuiKey_GamepadDpadLeft, XINPUT_GAMEPAD_DPAD_LEFT},
		{ImGuiKey_GamepadDpadRight, XINPUT_GAMEPAD_DPAD_RIGHT},
		{ImGuiKey_GamepadL1, XINPUT_GAMEPAD_LEFT_SHOULDER},
		{ImGuiKey_GamepadR1, XINPUT_GAMEPAD_RIGHT_SHOULDER},
		{ImGuiKey_GamepadL3, XINPUT_GAMEPAD_LEFT_THUMB},
		{ImGuiKey_GamepadR3, XINPUT_GAMEPAD_RIGHT_THUMB},
	};

	struct Pad {
		bool searched = false;
		HMODULE module = nullptr;
		XInputGetStateFn get_state = nullptr;
		int user = -1; // -1 = none
		ULONGLONG next_scan = 0;
		bool fed = false;
	};

	static Pad pad;

	static void FindXInput()
	{
		pad.searched = true;
		constexpr const wchar_t* kNames[] = {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"};
		for (const wchar_t* name : kNames)
			if (GetModuleHandleExW(0, name, &pad.module))
				break;
		if (!pad.module)
			for (const wchar_t* name : kNames)
				if ((pad.module = LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) != nullptr)
					break;
		if (pad.module)
			pad.get_state = reinterpret_cast<XInputGetStateFn>(GetProcAddress(pad.module, "XInputGetState"));
	}

	static float Axis(int value, int dead_zone, int full)
	{
		const float amount = static_cast<float>(value - dead_zone) / static_cast<float>(full - dead_zone);
		return std::clamp(amount, 0.0f, 1.0f);
	}

	static void FeedStick(ImGuiIO& io, ImGuiKey key, float amount)
	{
		io.AddKeyAnalogEvent(key, amount > kStickPress, amount);
	}

	static void ReleasePad(ImGuiIO& io)
	{
		if (!pad.fed)
			return;
		pad.fed = false;
		for (const PadButton& button : kPadButtons)
			io.AddKeyEvent(button.key, false);
		for (int key = ImGuiKey_GamepadL2; key <= ImGuiKey_GamepadRStickDown; ++key)
			if (key != ImGuiKey_GamepadL3 && key != ImGuiKey_GamepadR3)
				io.AddKeyAnalogEvent(static_cast<ImGuiKey>(key), false, 0.0f);
	}

	static void FeedGamepad(ImGuiIO& io)
	{
		if (!pad.searched)
			FindXInput();
		if (!pad.get_state)
			return;

		XINPUT_STATE state = {};
		bool connected = pad.user >= 0 && pad.get_state(static_cast<DWORD>(pad.user), &state) == ERROR_SUCCESS;
		if (!connected)
		{
			pad.user = -1;
			const ULONGLONG now = GetTickCount64();
			if (now >= pad.next_scan)
			{
				pad.next_scan = now + kPadScanIntervalMs;
				for (DWORD user = 0; user < XUSER_MAX_COUNT && !connected; ++user)
				{
					if (pad.get_state(user, &state) == ERROR_SUCCESS)
					{
						pad.user = static_cast<int>(user);
						connected = true;
					}
				}
			}
		}
		if (!connected)
		{
			ReleasePad(io);
			io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
			return;
		}

		io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
		pad.fed = true;
		const XINPUT_GAMEPAD& gamepad = state.Gamepad;
		for (const PadButton& button : kPadButtons)
			io.AddKeyEvent(button.key, (gamepad.wButtons & button.mask) != 0);

		const float left_trigger = Axis(gamepad.bLeftTrigger, XINPUT_GAMEPAD_TRIGGER_THRESHOLD, 255);
		const float right_trigger = Axis(gamepad.bRightTrigger, XINPUT_GAMEPAD_TRIGGER_THRESHOLD, 255);
		io.AddKeyAnalogEvent(ImGuiKey_GamepadL2, left_trigger > 0.0f, left_trigger);
		io.AddKeyAnalogEvent(ImGuiKey_GamepadR2, right_trigger > 0.0f, right_trigger);

		constexpr int dead = XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
		FeedStick(io, ImGuiKey_GamepadLStickLeft, Axis(-gamepad.sThumbLX, dead, 32768));
		FeedStick(io, ImGuiKey_GamepadLStickRight, Axis(gamepad.sThumbLX, dead, 32767));
		FeedStick(io, ImGuiKey_GamepadLStickUp, Axis(gamepad.sThumbLY, dead, 32767));
		FeedStick(io, ImGuiKey_GamepadLStickDown, Axis(-gamepad.sThumbLY, dead, 32768));
		FeedStick(io, ImGuiKey_GamepadRStickLeft, Axis(-gamepad.sThumbRX, dead, 32768));
		FeedStick(io, ImGuiKey_GamepadRStickRight, Axis(gamepad.sThumbRX, dead, 32767));
		FeedStick(io, ImGuiKey_GamepadRStickUp, Axis(gamepad.sThumbRY, dead, 32767));
		FeedStick(io, ImGuiKey_GamepadRStickDown, Axis(-gamepad.sThumbRY, dead, 32768));
	}

	int ToVirtualKey(ImGuiKey key)
	{
		if (key >= ImGuiKey_A && key <= ImGuiKey_Z)
			return 'A' + (key - ImGuiKey_A);
		if (key >= ImGuiKey_0 && key <= ImGuiKey_9)
			return '0' + (key - ImGuiKey_0);
		if (key >= ImGuiKey_F1 && key <= ImGuiKey_F24)
			return VK_F1 + (key - ImGuiKey_F1);
		if (key >= ImGuiKey_Keypad0 && key <= ImGuiKey_Keypad9)
			return VK_NUMPAD0 + (key - ImGuiKey_Keypad0);
		for (const KeyPair& pair : kNamed)
			if (pair.key == key)
				return pair.vk;
		return 0;
	}

	bool IsGameFocused()
	{
		const HWND foreground = GetForegroundWindow();
		if (!foreground)
			return false;
		DWORD process = 0;
		GetWindowThreadProcessId(foreground, &process);
		return process == GetCurrentProcessId();
	}

	bool IsChordDown(ImGuiKeyChord chord)
	{
		const ImGuiKey key = static_cast<ImGuiKey>(chord & ~ImGuiMod_Mask_);
		const int vk = ToVirtualKey(key);
		if (vk == 0 || !IsGameFocused() || !IsDown(vk))
			return false;

		const bool ctrl = IsDown(VK_CONTROL);
		const bool shift = IsDown(VK_SHIFT);
		const bool alt = IsDown(VK_MENU);
		return ctrl == ((chord & ImGuiMod_Ctrl) != 0) && shift == ((chord & ImGuiMod_Shift) != 0) &&
			   alt == ((chord & ImGuiMod_Alt) != 0);
	}

	bool Edge::Pressed(ImGuiKeyChord chord)
	{
		// Just rebound: the new key is usually still held from the capture.
		if (chord != last_chord)
		{
			last_chord = chord;
			was_down = true;
		}
		const bool down = IsChordDown(chord);
		const bool pressed = down && !was_down;
		was_down = down;
		return pressed;
	}

	void FeedImGui()
	{
		if (!IsGameFocused())
			return;

		ImGuiIO& io = ImGui::GetIO();
		io.AddKeyEvent(ImGuiMod_Ctrl, IsDown(VK_CONTROL));
		io.AddKeyEvent(ImGuiMod_Shift, IsDown(VK_SHIFT));
		io.AddKeyEvent(ImGuiMod_Alt, IsDown(VK_MENU));

		for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k)
		{
			const ImGuiKey key = static_cast<ImGuiKey>(k);
			if (key >= ImGuiKey_MouseLeft && key <= ImGuiKey_MouseWheelY)
				continue;
			if (const int vk = ToVirtualKey(key))
				io.AddKeyEvent(key, IsDown(vk));
		}

		const bool swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0;
		io.AddMouseButtonEvent(ImGuiMouseButton_Left, IsDown(swapped ? VK_RBUTTON : VK_LBUTTON));
		io.AddMouseButtonEvent(ImGuiMouseButton_Right, IsDown(swapped ? VK_LBUTTON : VK_RBUTTON));
		io.AddMouseButtonEvent(ImGuiMouseButton_Middle, IsDown(VK_MBUTTON));

		FeedGamepad(io);
	}

	void Shutdown()
	{
		if (pad.module)
			FreeLibrary(pad.module);
		pad = Pad();
	}

}
