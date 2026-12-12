#include <windows.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#define EXPORT __declspec(dllexport)

namespace Fake {

	static std::vector<uint64_t> args;
	static uint64_t current_hash = 0;
	static alignas(16) uint64_t result[8];
	static FILE* log_file = nullptr;
	static LARGE_INTEGER freq{}, start{};
	static double last_frame_time = 0.0;
	static float frame_dt = 1.0f / 60.0f;
	static double next_log = 0.0;
	static std::set<uint64_t> unhandled;
	static std::set<std::string> bones_asked;
	static HANDLE script_thread = nullptr;
	static std::atomic<bool> unregistered{false};
	static std::atomic<bool> parked{false};

	static constexpr double kKillTime = 5.0;
	static constexpr double kAimStart = 1.0;
	static constexpr double kAimEnd = 10.0;

	static float rel_heading = -6.0f;
	static float rel_pitch = 0.0f;

	static std::atomic<bool> kit{false};
	static std::atomic<bool> kit_aiming{false};
	static std::atomic<bool> kit_dead_100{false};
	static std::atomic<bool> kit_dead_101{false};

	struct V3 { float x, y, z; };

	static double Now()
	{
		LARGE_INTEGER c;
		QueryPerformanceCounter(&c);
		return double(c.QuadPart - start.QuadPart) / double(freq.QuadPart);
	}

	static V3 PedPos(int ped, double t)
	{
		if (ped == 100)
			return {float(4.0 * std::cos(t)), float(25.0 + 4.0 * std::sin(t)), 1.0f};
		if (ped == 101)
			return {-3.0f, 30.0f, 1.0f};
		return {0.0f, 0.0f, 1.0f};
	}
	static V3 PedVel(int ped, double t)
	{
		if (ped == 100)
			return {float(-4.0 * std::sin(t)), float(4.0 * std::cos(t)), 0.0f};
		return {0, 0, 0};
	}
	static bool PedDead(int ped, double t)
	{
		if (kit)
			return (ped == 100 && kit_dead_100) || (ped == 101 && kit_dead_101);
		return ped == 100 && t >= kKillTime;
	}
	static bool Aiming(double t) { return kit ? kit_aiming.load() : (t >= kAimStart && t < kAimEnd); }

	static constexpr float kDeg = 3.14159265f / 180.0f;
	static float Wrap(float d) { while (d > 180) d -= 360; while (d < -180) d += 360; return d; }
	static float CamHeading() { return Wrap(rel_heading); }
	static V3 CamPos() { return {0.0f, 0.0f, 1.6f}; }
	static V3 CamForward()
	{
		const float h = CamHeading() * kDeg, p = rel_pitch * kDeg;
		return {-std::sin(h) * std::cos(p), std::cos(h) * std::cos(p), std::sin(p)};
	}
	static float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
	static V3 Sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
	static float Len(V3 a) { return std::sqrt(Dot(a, a)); }
	static float AngleTo(V3 point)
	{
		V3 d = Sub(point, CamPos());
		float c = Dot(d, CamForward()) / Len(d);
		c = c > 1 ? 1 : (c < -1 ? -1 : c);
		return std::acos(c) / kDeg;
	}

	static bool Project(V3 point, float* sx, float* sy)
	{
		const float h = CamHeading() * kDeg;
		const V3 f = CamForward(), r{std::cos(h), std::sin(h), 0.0f};
		const V3 u{r.y * f.z - r.z * f.y, r.z * f.x - r.x * f.z, r.x * f.y - r.y * f.x};
		const V3 d = Sub(point, CamPos());
		const float z = Dot(d, f);
		const float tv = std::tan(50.0f * kDeg * 0.5f);
		if (z <= 0.1f || !sx || !sy)
			return false;
		*sx = 0.5f + 0.5f * (Dot(d, r) / z) / (tv * 16.0f / 9.0f);
		*sy = 0.5f - 0.5f * (Dot(d, u) / z) / tv;
		return true;
	}

	static float BoneOffset(int index)
	{
		switch (index) { case 1: return 0.65f; case 2: return 0.5f; case 3: return 0.35f; case 4: return 0.0f; default: return 0.0f; }
	}

	static float ArgF(size_t i) { float f = 0; if (i < args.size()) std::memcpy(&f, &args[i], 4); return f; }
	static int ArgI(size_t i) { return i < args.size() ? int(int32_t(args[i])) : 0; }
	template <typename T> static T* ArgP(size_t i) { return i < args.size() ? reinterpret_cast<T*>(args[i]) : nullptr; }

	static void RetI(int v) { result[0] = uint64_t(uint32_t(v)); }
	static void RetF(float v) { std::memcpy(&result[0], &v, 4); }
	static void RetV(V3 v) { std::memcpy(&result[0], &v.x, 4); std::memcpy(&result[1], &v.y, 4); std::memcpy(&result[2], &v.z, 4); }

	static void Log(const char* fmt, ...)
	{
		if (!log_file) return;
		va_list ap; va_start(ap, fmt);
		std::fprintf(log_file, "[%6.2f] ", Now());
		std::vfprintf(log_file, fmt, ap);
		std::fprintf(log_file, "\n");
		std::fflush(log_file);
		va_end(ap);
	}

	struct Stats {
		int frames, disable_all, frontend, cursor, set_heading, set_pitch, targeting_mode, simulate_aim, unhandled;
		float max_err_after_settle_100, max_err_after_settle_101, final_err;
		int cam_target;
		int script_stopped;
		int disabled_accept, disabled_whistle, disabled_move, disabled_jump, disabled_look;
		int cursor_hand;
		int cursor_style;
	};
	static Stats stats{};

	extern "C" EXPORT const Stats* FakeStats() { return &stats; }

	extern "C" EXPORT long long FakeClockStart() { return start.QuadPart; }

	extern "C" EXPORT void FakeKitMode() { kit = true; }
	extern "C" EXPORT void FakeSetAiming(int aiming) { kit_aiming = aiming != 0; }
	extern "C" EXPORT void FakeSetDead(int ped, int dead) { (ped == 100 ? kit_dead_100 : kit_dead_101) = dead != 0; }
	extern "C" EXPORT int FakeIsDead(int ped) { return PedDead(ped, Now()); }
	extern "C" EXPORT int FakeProjectPed(int ped, float* feet_x, float* feet_y, float* head_x, float* head_y)
	{
		V3 feet = PedPos(ped, Now());
		feet.z = 0.0f;
		V3 head = feet;
		head.z = 1.8f;
		return Project(feet, feet_x, feet_y) && Project(head, head_x, head_y);
	}
	extern "C" EXPORT void FakeResetCamera() { rel_heading = -6.0f; rel_pitch = 0.0f; }

	static void ScriptRegister(HINSTANCE module, void (*fn)())
	{
		Log("scriptRegister(%p, %p)", (void*)module, (void*)fn);
		// A reload after an unload registers a new script; the old thread stays parked.
		unregistered = false;
		parked = false;
		script_thread = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD { reinterpret_cast<void (*)()>(p)(); return 0; },
			reinterpret_cast<LPVOID>(fn), 0, nullptr);
	}

	// The script parks at its next scriptWait, which doesn't need the loader lock we hold here.
	static void ScriptUnregister(HINSTANCE module)
	{
		Log("scriptUnregister(%p)", (void*)module);
		unregistered = true;
		for (int i = 0; i < 400 && script_thread && !parked; ++i)
			Sleep(5);
		stats.script_stopped = parked ? 1 : 0;
	}

	static void ParkIfUnregistered()
	{
		if (!unregistered)
			return;
		parked = true;
		for (;;)
			Sleep(INFINITE);
	}

	static void ScriptWait(DWORD ms)
	{
		ParkIfUnregistered();
		stats.frames++;
		const double t = Now();

		if (!kit && t >= next_log)
		{
			next_log = t + 0.25;
			const bool alive = !PedDead(100, t);
			V3 p100 = PedPos(100, t); p100.z += 0.35f;
			V3 p101 = PedPos(101, t); p101.z += 0.35f;
			const float e100 = AngleTo(p100), e101 = AngleTo(p101);
			Log("cam heading %7.2f pitch %6.2f | angle to #100 chest %6.2f%s | to #101 chest %6.2f | aiming %d",
				CamHeading(), rel_pitch, e100, alive ? "" : " (dead)", e101, int(Aiming(t)));
			if (Aiming(t))
			{
				if (alive && t > kAimStart + 1.0) stats.max_err_after_settle_100 = max(stats.max_err_after_settle_100, e100);
				if (!alive && t > kKillTime + 1.0) stats.max_err_after_settle_101 = max(stats.max_err_after_settle_101, e101);
				stats.final_err = alive ? e100 : e101;
				stats.cam_target = (alive && e100 < e101) ? 100 : 101;
			}
		}

		Sleep(ms > 15 ? ms : 15);
		ParkIfUnregistered();
		const double now = Now();
		frame_dt = float(now - last_frame_time);
		last_frame_time = now;
	}

	static void NativeInit(UINT64 hash)
	{
		current_hash = hash;
		args.clear();
	}

	static void NativePush64(UINT64 value) { args.push_back(value); }

	static PUINT64 NativeCall()
	{
		std::memset(result, 0, sizeof(result));
		const double t = Now();
		switch (current_hash)
		{
		// PLAYER
		case 0x217E9DC48139933D: RetI(0); break;                       // PLAYER_ID
		case 0x096275889B8E0EE0: RetI(1); break;                       // PLAYER_PED_ID
		case 0xBFFB35986CAAE58C: RetI(1); break;                       // IS_PLAYER_PLAYING
		case 0x2E9C3FCB6798F397: RetI(0); break;                       // IS_PLAYER_DEAD
		case 0x7964097FCE4C244B: RetI(1); break;                       // IS_PLAYER_CONTROL_ON
		case 0x936F967D4BE1CE9D: RetI(Aiming(t)); break;               // IS_PLAYER_FREE_AIMING
		case 0xA6817C110B830EAD: RetI(0); break;                       // GET_ENTITY_PLAYER_IS_FREE_AIMING_AT
		case 0x9BAB31815159ABCF: RetI(7); break;                       // GET_PLAYER_GROUP
		case 0xD66A941F401E7302: stats.targeting_mode++; break;        // SET_PLAYER_TARGETING_MODE
		case 0xE0447DEF81CCDFD2: stats.simulate_aim++; break;          // SET_PLAYER_SIMULATE_AIMING
		// PED
		case 0xB980061DA992779D: RetI(1); break;                       // IS_PED_HUMAN
		case 0x12534C348C6CB68B: RetI(ArgI(0) == 1); break;            // IS_PED_A_PLAYER
		case 0x3317DEDB88C95038: RetI(PedDead(ArgI(0), t)); break;     // IS_PED_DEAD_OR_DYING
		case 0xD839450756ED5A80: RetI(PedDead(ArgI(0), t)); break;     // IS_PED_FATALLY_INJURED
		case 0x3AA24CCC0D451379: RetI(0); break;                       // IS_PED_HOGTIED
		case 0xB655DB7582AEC805: RetI(0); break;                       // IS_PED_INCAPACITATED
		case 0x4859F1FC66A6278E: RetI(ArgI(0) == 100 || ArgI(0) == 101); break; // IS_PED_IN_COMBAT
		case 0xEBA5AD3A0EAF7121: RetI(5); break;                       // GET_RELATIONSHIP_BETWEEN_PEDS
		case 0x9BB01E3834671191: RetI(0); break;                       // IS_PED_GROUP_MEMBER
		case 0xE7E11B8DCBED1058: RetI(0); break;                       // GET_MOUNT
		case 0x460BC76A0E10655E: RetI(0); break;                       // IS_PED_ON_MOUNT
		// ENTITY
		case 0xD42BD6EB2E0F1677: { int e = ArgI(0); RetI(e == 1 || e == 100 || e == 101); break; } // DOES_ENTITY_EXIST
		case 0xA86D5F069399F44D: RetV(PedPos(ArgI(0), t)); break;      // GET_ENTITY_COORDS
		case 0x4805D2B1D8CF94A9: RetV(PedVel(ArgI(0), t)); break;      // GET_ENTITY_VELOCITY
		case 0xC230DD956E2F5507: RetF(0.0f); break;                    // GET_ENTITY_HEADING
		case 0x7D5B1F88E7504BBA: RetI(PedDead(ArgI(0), t)); break;     // IS_ENTITY_DEAD
		case 0xFCDFF7B72D23A1AC: RetI(1); break;                       // HAS_ENTITY_CLEAR_LOS_TO_ENTITY
		case 0xBACA8FE9C76C124E:                                       // GET_ENTITY_BONE_INDEX_BY_NAME
		{
			const char* name = ArgP<const char>(1);
			std::string s = name ? name : "";
			if (bones_asked.insert(s).second) Log("bone asked: %s", s.c_str());
			int index = -1;
			if (s == "skel_head") index = 1; else if (s == "skel_neck0") index = 2;
			else if (s == "skel_spine3") index = 3; else if (s == "skel_pelvis") index = 4;
			RetI(index);
			break;
		}
		case 0x82CFA50E34681CA5: { V3 p = PedPos(ArgI(0), t); p.z += BoneOffset(ArgI(1)); RetV(p); break; } // bone pos
		// CAM
		case 0x595320200B98596E: RetV(CamPos()); break;                // GET_GAMEPLAY_CAM_COORD
		case 0x0252D2B5582957A6: RetV({rel_pitch, 0.0f, CamHeading()}); break; // GET_GAMEPLAY_CAM_ROT
		case 0xC4ABF536048998AA: RetF(rel_heading); break;             // GET_GAMEPLAY_CAM_RELATIVE_HEADING
		case 0x5D1EB123EAC5D071: rel_heading = Wrap(ArgF(0)); stats.set_heading++; break; // SET_..._HEADING
		case 0x99AADEBBA803F827: RetF(rel_pitch); break;               // GET_GAMEPLAY_CAM_RELATIVE_PITCH
		case 0xFB760AF4F537B8BF: rel_pitch = ArgF(0); stats.set_pitch++; break; // SET_..._PITCH
		case 0x8660EA714834E412: RetI(1); break;                       // IS_GAMEPLAY_CAM_RENDERING
		case 0x04AF77971E508F6A: RetF(50.0f); break;                   // GET_FINAL_RENDERED_CAM_FOV
		case 0x698F456FB909E077: RetI(Aiming(t)); break;               // IS_AIM_CAM_ACTIVE
		case 0xF5472C80DF2FF847: RetI(0); break;                       // IS_SCREEN_FADED_OUT
		// GRAPHICS
		case 0xCB50D7AFCC8B0EC6:                                       // GET_SCREEN_COORD_FROM_WORLD_COORD
			RetI(Project({ArgF(0), ArgF(1), ArgF(2)}, ArgP<float>(3), ArgP<float>(4)));
			break;
		// PAD / HUD / misc
		case 0xF3A21BCD95725A4A: case 0xE2587F8CBBD87B1D: case 0xEC3C9B8D5327B563: break; // controls: nothing pressed
		case 0xFE99B66D079CF6BC:                                       // DISABLE_CONTROL_ACTION
			switch (uint32_t(ArgI(1)))
			{
			case 0xC7B5340A: stats.disabled_accept++; break;  // INPUT_FRONTEND_ACCEPT (Enter / A)
			case 0x24978A28: stats.disabled_whistle++; break; // INPUT_WHISTLE (D-pad up)
			case 0x4D8FB4C1: stats.disabled_move++; break;    // INPUT_MOVE_LR
			case 0xD9D0E1C0: stats.disabled_jump++; break;    // INPUT_JUMP (Space)
			case 0xA987235F: stats.disabled_look++; break;    // INPUT_LOOK_LR
			}
			break;
		case 0x5F4B6931816E599B: stats.disable_all++; break;           // DISABLE_ALL_CONTROL_ACTIONS
		case 0x535384D6067BA42E: RetI(0); break;                       // IS_PAUSE_MENU_ACTIVE
		case 0x56CE42A528156A67: stats.frontend++; break;              // DISABLE_FRONTEND_THIS_FRAME
		case 0xF12E4CCAF249DC10: stats.cursor++; break;                // SET_MOUSE_CURSOR_THIS_FRAME
		case 0x7F5858AAB5A58CCE:                                       // SET_MOUSE_CURSOR_STYLE
			stats.cursor_style = ArgI(0);
			if (stats.cursor_style == 9 || stats.cursor_style == 10) stats.cursor_hand++;
			break;
		case 0xB54ADBE65D528FCB: RetI(0); break;                       // IS_LOADING_SCREEN_VISIBLE
		case 0x4F67E8ECA7D3F667: RetI(int(t * 1000.0)); break;         // GET_GAME_TIMER
		case 0x5E72022914CE3C38: RetF(frame_dt); break;                // GET_FRAME_TIME
		case 0x3A87E44BB9A01D54:                                       // GET_CURRENT_PED_WEAPON
			if (uint32_t* weapon = ArgP<uint32_t>(1)) *weapon = 0x169F59F7;
			RetI(1);
			break;
		default:
			if (unhandled.insert(current_hash).second)
			{
				stats.unhandled++;
				Log("UNHANDLED native 0x%016llX (%zu args)", (unsigned long long)current_hash, args.size());
			}
			break;
		}
		return result;
	}

	static int WorldGetAllPeds(int* arr, int size)
	{
		const int peds[] = {1, 100, 101};
		int n = 0;
		for (int p : peds)
			if (n < size) arr[n++] = p;
		return n;
	}

}

EXPORT void scriptRegister(HINSTANCE module, void (*fn)()) { Fake::ScriptRegister(module, fn); }
EXPORT void scriptUnregister(HINSTANCE module) { Fake::ScriptUnregister(module); }
EXPORT void scriptWait(DWORD ms) { Fake::ScriptWait(ms); }
EXPORT void nativeInit(UINT64 hash) { Fake::NativeInit(hash); }
EXPORT void nativePush64(UINT64 value) { Fake::NativePush64(value); }
EXPORT PUINT64 nativeCall() { return Fake::NativeCall(); }
EXPORT int worldGetAllPeds(int* arr, int size) { return Fake::WorldGetAllPeds(arr, size); }

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		QueryPerformanceFrequency(&Fake::freq);
		QueryPerformanceCounter(&Fake::start);
		Fake::log_file = std::fopen("fake_world.log", "w");
		Fake::Log("fake ScriptHookRDR2 loaded");
	}
	return TRUE;
}
