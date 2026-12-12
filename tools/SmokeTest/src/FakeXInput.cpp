#include <windows.h>

// XINPUT_GAMEPAD / XINPUT_STATE layout; Xinput.h would clash with our XInputGetState.
struct Gamepad { WORD buttons; BYTE left_trigger, right_trigger; SHORT lx, ly, rx, ry; };
struct State { DWORD packet; Gamepad pad; };

static volatile WORD g_buttons = 0;
static volatile DWORD g_packet = 1;
static volatile LONG g_reads = 0;

extern "C" __declspec(dllexport) DWORD WINAPI XInputGetState(DWORD user, State* state)
{
	if (user != 0 || !state) return ERROR_DEVICE_NOT_CONNECTED;
	InterlockedIncrement(&g_reads);
	ZeroMemory(state, sizeof(*state));
	state->packet = g_packet;
	state->pad.buttons = g_buttons;
	return ERROR_SUCCESS;
}

extern "C" __declspec(dllexport) void FakePadSet(WORD buttons)
{
	if (buttons == g_buttons) return;
	g_buttons = buttons;
	++g_packet;
}

extern "C" __declspec(dllexport) LONG FakePadReads() { return g_reads; }
