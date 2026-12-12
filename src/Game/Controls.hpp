#pragma once

#include "Game/Joaat.hpp"

// RDR2 control actions are joaat hashes of their names ig
namespace Controls {

	inline constexpr int PlayerControl = 0;

	inline constexpr Hash Aim = Joaat("INPUT_AIM");
	inline constexpr Hash Attack = Joaat("INPUT_ATTACK");
	inline constexpr Hash LookLeftRight = Joaat("INPUT_LOOK_LR");
	inline constexpr Hash LookUpDown = Joaat("INPUT_LOOK_UD");
	inline constexpr Hash SelectWeapon = Joaat("INPUT_SELECT_WEAPON");
	inline constexpr Hash OpenWheelMenu = Joaat("INPUT_OPEN_WHEEL_MENU");
	inline constexpr Hash MeleeAttack = Joaat("INPUT_MELEE_ATTACK");
	inline constexpr Hash HorseAim = Joaat("INPUT_HORSE_AIM");
	inline constexpr Hash HorseAttack = Joaat("INPUT_HORSE_ATTACK");
	inline constexpr Hash NextCamera = Joaat("INPUT_NEXT_CAMERA");

}

namespace Weapons {

	inline constexpr Hash Unarmed = Joaat("WEAPON_UNARMED");

}
