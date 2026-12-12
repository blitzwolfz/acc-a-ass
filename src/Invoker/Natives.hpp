#pragma once

#include "Invoker/Invoker.hpp"

//https://alloc8or.re/rdr3/nativedb/

// clang-format off
namespace PLAYER {
	inline Player PLAYER_ID() { return Invoker::Invoke<Player>(0x217E9DC48139933D); }
	inline Ped PLAYER_PED_ID() { return Invoker::Invoke<Ped>(0x096275889B8E0EE0); }
	inline BOOL IS_PLAYER_PLAYING(Player player) { return Invoker::Invoke<BOOL>(0xBFFB35986CAAE58C, player); }
	inline BOOL IS_PLAYER_DEAD(Player player) { return Invoker::Invoke<BOOL>(0x2E9C3FCB6798F397, player); }
	inline BOOL IS_PLAYER_CONTROL_ON(Player player) { return Invoker::Invoke<BOOL>(0x7964097FCE4C244B, player); }
	inline BOOL IS_PLAYER_FREE_AIMING(Player player) { return Invoker::Invoke<BOOL>(0x936F967D4BE1CE9D, player); }
	inline BOOL GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(Player player, Entity* entity) { return Invoker::Invoke<BOOL>(0xA6817C110B830EAD, player, entity); }
	inline int GET_PLAYER_GROUP(Player player) { return Invoker::Invoke<int>(0x9BAB31815159ABCF, player); }
	// enum eTargetingMode { INVALID = -1, CASUAL (Wide) = 0, NORMAL = 1, HARD (Narrow) = 2, EXPERT (Free Aim) = 3 }
	inline void SET_PLAYER_TARGETING_MODE(int targetMode) { Invoker::Invoke<void>(0xD66A941F401E7302, targetMode); }
	inline void SET_PLAYER_SIMULATE_AIMING(Player player, BOOL toggle) { Invoker::Invoke<void>(0xE0447DEF81CCDFD2, player, toggle); }
}

namespace PED {
	inline BOOL IS_PED_HUMAN(Ped ped) { return Invoker::Invoke<BOOL>(0xB980061DA992779D, ped); }
	inline BOOL IS_PED_A_PLAYER(Ped ped) { return Invoker::Invoke<BOOL>(0x12534C348C6CB68B, ped); }
	inline BOOL IS_PED_DEAD_OR_DYING(Ped ped, BOOL p1) { return Invoker::Invoke<BOOL>(0x3317DEDB88C95038, ped, p1); }
	inline BOOL IS_PED_FATALLY_INJURED(Ped ped) { return Invoker::Invoke<BOOL>(0xD839450756ED5A80, ped); }
	inline BOOL IS_PED_HOGTIED(Ped ped) { return Invoker::Invoke<BOOL>(0x3AA24CCC0D451379, ped); }
	inline BOOL IS_PED_INCAPACITATED(Ped ped) { return Invoker::Invoke<BOOL>(0xB655DB7582AEC805, ped); }
	inline BOOL IS_PED_IN_COMBAT(Ped ped, Ped target) { return Invoker::Invoke<BOOL>(0x4859F1FC66A6278E, ped, target); }
	inline int GET_RELATIONSHIP_BETWEEN_PEDS(Ped ped1, Ped ped2) { return Invoker::Invoke<int>(0xEBA5AD3A0EAF7121, ped1, ped2); }
	inline BOOL IS_PED_GROUP_MEMBER(Ped ped, int groupId, BOOL p2) { return Invoker::Invoke<BOOL>(0x9BB01E3834671191, ped, groupId, p2); }
	inline Ped GET_MOUNT(Ped ped) { return Invoker::Invoke<Ped>(0xE7E11B8DCBED1058, ped); }
	inline BOOL IS_PED_ON_MOUNT(Ped ped) { return Invoker::Invoke<BOOL>(0x460BC76A0E10655E, ped); }
}

namespace ENTITY {
	inline BOOL DOES_ENTITY_EXIST(Entity entity) { return Invoker::Invoke<BOOL>(0xD42BD6EB2E0F1677, entity); }
	inline NativeVector3 GET_ENTITY_COORDS(Entity entity, BOOL alive, BOOL realCoords) { return Invoker::Invoke<NativeVector3>(0xA86D5F069399F44D, entity, alive, realCoords); }
	inline NativeVector3 GET_ENTITY_VELOCITY(Entity entity, int p1) { return Invoker::Invoke<NativeVector3>(0x4805D2B1D8CF94A9, entity, p1); }
	inline float GET_ENTITY_HEADING(Entity entity) { return Invoker::Invoke<float>(0xC230DD956E2F5507, entity); }
	inline BOOL IS_ENTITY_DEAD(Entity entity) { return Invoker::Invoke<BOOL>(0x7D5B1F88E7504BBA, entity); }
	inline BOOL HAS_ENTITY_CLEAR_LOS_TO_ENTITY(Entity entity1, Entity entity2, int traceType) { return Invoker::Invoke<BOOL>(0xFCDFF7B72D23A1AC, entity1, entity2, traceType); }
	inline int GET_ENTITY_BONE_INDEX_BY_NAME(Entity entity, const char* boneName) { return Invoker::Invoke<int>(0xBACA8FE9C76C124E, entity, boneName); }
	inline NativeVector3 GET_WORLD_POSITION_OF_ENTITY_BONE(Entity entity, int boneIndex) { return Invoker::Invoke<NativeVector3>(0x82CFA50E34681CA5, entity, boneIndex); }
}

namespace CAM {
	inline NativeVector3 GET_GAMEPLAY_CAM_COORD() { return Invoker::Invoke<NativeVector3>(0x595320200B98596E); }
	// rotationOrder 2 = the usual XYZ order; x = pitch, y = roll, z = heading, in degrees.
	inline NativeVector3 GET_GAMEPLAY_CAM_ROT(int rotationOrder) { return Invoker::Invoke<NativeVector3>(0x0252D2B5582957A6, rotationOrder); }
	inline float GET_GAMEPLAY_CAM_RELATIVE_HEADING() { return Invoker::Invoke<float>(0xC4ABF536048998AA); }
	// heading in degrees relative to the player ped; p1 is 1.0 in R* scripts.
	inline void SET_GAMEPLAY_CAM_RELATIVE_HEADING(float heading, float p1) { Invoker::Invoke<void>(0x5D1EB123EAC5D071, heading, p1); }
	inline float GET_GAMEPLAY_CAM_RELATIVE_PITCH() { return Invoker::Invoke<float>(0x99AADEBBA803F827); }
	// Value2 is always 1.0 in R* scripts.
	inline void SET_GAMEPLAY_CAM_RELATIVE_PITCH(float x, float Value2) { Invoker::Invoke<void>(0xFB760AF4F537B8BF, x, Value2); }
	inline BOOL IS_GAMEPLAY_CAM_RENDERING() { return Invoker::Invoke<BOOL>(0x8660EA714834E412); }
	inline float GET_FINAL_RENDERED_CAM_FOV() { return Invoker::Invoke<float>(0x04AF77971E508F6A); }
	inline BOOL IS_AIM_CAM_ACTIVE() { return Invoker::Invoke<BOOL>(0x698F456FB909E077); }
	inline BOOL IS_SCREEN_FADED_OUT() { return Invoker::Invoke<BOOL>(0xF5472C80DF2FF847); }
}

namespace GRAPHICS {
	// screenX / screenY come back normalized to 0..1 (top-left origin). Returns FALSE when the point is off screen.
	inline BOOL GET_SCREEN_COORD_FROM_WORLD_COORD(float worldX, float worldY, float worldZ, float* screenX, float* screenY) { return Invoker::Invoke<BOOL>(0xCB50D7AFCC8B0EC6, worldX, worldY, worldZ, screenX, screenY); }
}

namespace PAD {
	inline BOOL IS_CONTROL_PRESSED(int control, Hash action) { return Invoker::Invoke<BOOL>(0xF3A21BCD95725A4A, control, action); }
	inline BOOL IS_DISABLED_CONTROL_PRESSED(int control, Hash action) { return Invoker::Invoke<BOOL>(0xE2587F8CBBD87B1D, control, action); }
	inline float GET_CONTROL_NORMAL(int control, Hash action) { return Invoker::Invoke<float>(0xEC3C9B8D5327B563, control, action); }
	inline void DISABLE_CONTROL_ACTION(int control, Hash action, BOOL disableRelatedActions) { Invoker::Invoke<void>(0xFE99B66D079CF6BC, control, action, disableRelatedActions); }
	inline void DISABLE_ALL_CONTROL_ACTIONS(int control) { Invoker::Invoke<void>(0x5F4B6931816E599B, control); }
}

namespace HUD {
	inline BOOL IS_PAUSE_MENU_ACTIVE() { return Invoker::Invoke<BOOL>(0x535384D6067BA42E); }
	inline void DISABLE_FRONTEND_THIS_FRAME() { Invoker::Invoke<void>(0x56CE42A528156A67); }
}

namespace INTERACTION {
	inline void SET_MOUSE_CURSOR_THIS_FRAME() { Invoker::Invoke<void>(0xF12E4CCAF249DC10); }
	// Sprites (femga's rdr3_discoveries, graphics/HUD/cursor_sprites): 0 arrow, 9 open hand, 10 grabbing hand.
	inline void SET_MOUSE_CURSOR_STYLE(int spriteId) { Invoker::Invoke<void>(0x7F5858AAB5A58CCE, spriteId); }
}

namespace SCRIPT {
	inline BOOL IS_LOADING_SCREEN_VISIBLE() { return Invoker::Invoke<BOOL>(0xB54ADBE65D528FCB); }
}

namespace MISC {
	inline int GET_GAME_TIMER() { return Invoker::Invoke<int>(0x4F67E8ECA7D3F667); }
	inline float GET_FRAME_TIME() { return Invoker::Invoke<float>(0x5E72022914CE3C38); }
}

namespace WEAPON {
	// attachPoint 0 = the weapon in the main hand.
	inline BOOL GET_CURRENT_PED_WEAPON(Ped ped, Hash* weaponHash, BOOL p2, int attachPoint, BOOL p4) { return Invoker::Invoke<BOOL>(0x3A87E44BB9A01D54, ped, weaponHash, p2, attachPoint, p4); }
}
