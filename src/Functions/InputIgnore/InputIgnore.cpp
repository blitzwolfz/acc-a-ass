#include "Common.hpp"

#include "Functions/InputIgnore/InputIgnore.h"

#include "Game/Joaat.hpp"
#include "Invoker/Natives.hpp"

namespace Features::InputIgnore
{
    static constexpr int PlayerGroup = 0;
    static constexpr int FrontendGroup = 2;

    static constexpr Hash MenuKeys[] = {
        Joaat("INPUT_FRONTEND_ACCEPT"), Joaat("INPUT_FRONTEND_RDOWN"), Joaat("INPUT_GAME_MENU_ACCEPT"), Joaat("INPUT_STICKY_FEED_ACCEPT"),
        Joaat("INPUT_SKIP_CUTSCENE"),
        Joaat("INPUT_FRONTEND_CANCEL"), Joaat("INPUT_FRONTEND_RRIGHT"), Joaat("INPUT_GAME_MENU_CANCEL"), Joaat("INPUT_QUIT"),
        Joaat("INPUT_STICKY_FEED_CANCEL"), Joaat("INPUT_CAMERA_BACK"), Joaat("INPUT_CAMERA_PUT_AWAY"),
        Joaat("INPUT_FRONTEND_UP"), Joaat("INPUT_FRONTEND_NAV_UP"), Joaat("INPUT_GAME_MENU_UP"), Joaat("INPUT_FRONTEND_MAP_NAV_UP"),
        Joaat("INPUT_FRONTEND_DOWN"), Joaat("INPUT_FRONTEND_NAV_DOWN"), Joaat("INPUT_GAME_MENU_DOWN"), Joaat("INPUT_FRONTEND_MAP_NAV_DOWN"),
        Joaat("INPUT_FRONTEND_LEFT"), Joaat("INPUT_FRONTEND_NAV_LEFT"), Joaat("INPUT_GAME_MENU_LEFT"), Joaat("INPUT_FRONTEND_MAP_NAV_LEFT"),
        Joaat("INPUT_FRONTEND_RIGHT"), Joaat("INPUT_FRONTEND_NAV_RIGHT"), Joaat("INPUT_GAME_MENU_RIGHT"), Joaat("INPUT_FRONTEND_MAP_NAV_RIGHT"),
        Joaat("INPUT_FRONTEND_SCROLL_AXIS_X"), Joaat("INPUT_FRONTEND_SCROLL_AXIS_Y"), Joaat("INPUT_DOCUMENT_SCROLL"),
        Joaat("INPUT_DOCUMENT_SCROLL_UP_ONLY"), Joaat("INPUT_DOCUMENT_SCROLL_DOWN_ONLY"), Joaat("INPUT_DOCUMENT_PAGE_PREV"),
        Joaat("INPUT_DOCUMENT_PAGE_NEXT"),
        Joaat("INPUT_SPRINT"), Joaat("INPUT_HORSE_SPRINT"), Joaat("INPUT_VEH_ACCELERATE"), Joaat("INPUT_VEH_CAR_ACCELERATE"),
        Joaat("INPUT_VEH_DRAFT_ACCELERATE"), Joaat("INPUT_VEH_BOAT_ACCELERATE"), Joaat("INPUT_VEH_HANDCART_ACCELERATE"), Joaat("INPUT_FRONTEND_Y"),
    };

    static constexpr Hash MouseKeyX[] = {
        Joaat("INPUT_SWITCH_SHOULDER"), Joaat("INPUT_QUICK_SELECT_SECONDARY_NAV_NEXT"),
    };

    static constexpr Hash ControllerButtons[] = {
        // D-pad Up
        Joaat("INPUT_WHISTLE"), Joaat("INPUT_WHISTLE_HORSEBACK"), Joaat("INPUT_INTERACT_OPTION1"), Joaat("INPUT_SADDLE_TRANSFER"),
        Joaat("INPUT_INSPECT_OPEN_SATCHEL"), Joaat("INPUT_CAMP_SETUP_TENT"), Joaat("INPUT_CAMP_BED_INSPECT"), Joaat("INPUT_INTERACT_HORSE_CARE"),
        Joaat("INPUT_AIM_IN_AIR"), Joaat("INPUT_SCRIPT_PAD_UP"), Joaat("INPUT_SNIPER_ZOOM_IN_SECONDARY"),
        // D-pad Down
        Joaat("INPUT_HUD_SPECIAL"), Joaat("INPUT_REVEAL_HUD"), Joaat("INPUT_SELECT_RADAR_MODE"), Joaat("INPUT_IRON_SIGHT"),
        Joaat("INPUT_TOGGLE_WEAPON_SCOPE"), Joaat("INPUT_INTERACT_OPTION2"), Joaat("INPUT_DROP_WEAPON"), Joaat("INPUT_SCRIPT_PAD_DOWN"),
        Joaat("INPUT_MULTIPLAYER_INFO"), Joaat("INPUT_SNIPER_ZOOM_OUT_SECONDARY"),
        // D-pad Left
        Joaat("INPUT_PLAYER_MENU"), Joaat("INPUT_OPEN_JOURNAL"), Joaat("INPUT_INTERACT_HORSE_BRUSH"), Joaat("INPUT_SWITCH_SHOULDER"),
        Joaat("INPUT_EMOTES_MANAGE"), Joaat("INPUT_THROW_GRENADE"), Joaat("INPUT_DETONATE"), Joaat("INPUT_CONTEXT_SECONDARY"),
        Joaat("INPUT_SCRIPT_PAD_LEFT"), Joaat("INPUT_QUICK_SELECT_SECONDARY_NAV_PREV"),
        // D-pad Right
        Joaat("INPUT_OPEN_SATCHEL_MENU"), Joaat("INPUT_OPEN_SATCHEL_HORSE_MENU"), Joaat("INPUT_SWITCH_FIRING_MODE"), Joaat("INPUT_QUICK_USE_ITEM"),
        Joaat("INPUT_INTERACT_HORSE_FEED"), Joaat("INPUT_SHOP_SELL"), Joaat("INPUT_VEH_HEADLIGHT"), Joaat("INPUT_TALK"), Joaat("INPUT_CONTEXT"),
        Joaat("INPUT_WEAPON_SPECIAL_TWO"), Joaat("INPUT_QUICK_SELECT_TOGGLE_SHORTCUT_ITEM"), Joaat("INPUT_SCRIPT_PAD_RIGHT"),
        // A
        Joaat("INPUT_CONTEXT_ACTION"), Joaat("INPUT_CONTEXT_A"), Joaat("INPUT_INTERACT_LOCKON_A"), Joaat("INPUT_REGULAR_RADAR"),
        Joaat("INPUT_SCRIPT_RDOWN"), Joaat("INPUT_VEH_ATTACK2"), Joaat("INPUT_MULTIPLAYER_DEAD_RESPAWN"),
        // B
        Joaat("INPUT_MELEE_ATTACK"), Joaat("INPUT_RELOAD"), Joaat("INPUT_INTERACT_NEG"), Joaat("INPUT_CONTEXT_B"), Joaat("INPUT_HOGTIE"),
        Joaat("INPUT_CUT_FREE"), Joaat("INPUT_INTERACT_LOCKON_NEG"), Joaat("INPUT_HORSE_STOP"), Joaat("INPUT_DROP_AMMO"),
        Joaat("INPUT_ANIMAL_EMOTE"), Joaat("INPUT_HORSE_MELEE"), Joaat("INPUT_HORSE_COMMAND_FLEE"), Joaat("INPUT_STOP_LEADING_ANIMAL"),
        Joaat("INPUT_CARRIABLE_SUICIDE"), Joaat("INPUT_INTERACT_HIT_CARRIABLE"), Joaat("INPUT_INTERROGATE_BEAT"),
        Joaat("INPUT_MELEE_GRAPPLE_ATTACK"), Joaat("INPUT_DISABLE_RADAR"), Joaat("INPUT_SCRIPT_RRIGHT"), Joaat("INPUT_SHOP_BOUNTY"),
        Joaat("INPUT_QUICK_SELECT_PUT_AWAY_ROD"),
        // LB
        Joaat("INPUT_OPEN_WHEEL_MENU"), Joaat("INPUT_TOGGLE_HOLSTER"), Joaat("INPUT_TWIRL_PISTOL"), Joaat("INPUT_PICKUP"),
        Joaat("INPUT_QUICK_EQUIP_ITEM"), Joaat("INPUT_SELECT_ITEM_WHEEL"), Joaat("INPUT_MELEE_HORSE_ATTACK_SECONDARY"), Joaat("INPUT_SCRIPT_LB"),
        Joaat("INPUT_FRONTEND_LB"), Joaat("INPUT_GAME_MENU_TAB_LEFT"),
        // RB
        Joaat("INPUT_COVER"), Joaat("INPUT_DIVE"), Joaat("INPUT_SPECIAL_ABILITY_ACTION"), Joaat("INPUT_PROMPT_PAGE_NEXT"),
        Joaat("INPUT_OPEN_EMOTE_WHEEL"), Joaat("INPUT_OPEN_EMOTE_WHEEL_HORSE"), Joaat("INPUT_EMOTE_GROUP_LINK"),
        Joaat("INPUT_EMOTE_GROUP_LINK_HORSE"), Joaat("INPUT_SELECT_NEXT_WHEEL"), Joaat("INPUT_MELEE_HORSE_ATTACK_PRIMARY"),
        Joaat("INPUT_EMOTES_FAVORITE"), Joaat("INPUT_INTERACT_LOCKON_STUDY_BINOCULARS"), Joaat("INPUT_INTERACT_LOCKON_TARGET_INFO"),
        Joaat("INPUT_VEH_BRAKE"), Joaat("INPUT_VEH_HANDBRAKE"), Joaat("INPUT_VEH_CAR_BRAKE"), Joaat("INPUT_VEH_DRAFT_BRAKE"),
        Joaat("INPUT_VEH_BOAT_BRAKE"), Joaat("INPUT_SCRIPT_RB"), Joaat("INPUT_FRONTEND_RB"), Joaat("INPUT_GAME_MENU_TAB_RIGHT"),
        Joaat("INPUT_EMOTE_TWIRL_GUN_HOLD"),
    };

    static constexpr Hash ControllerY[] = {
        Joaat("INPUT_ENTER"), Joaat("INPUT_LOOT"), Joaat("INPUT_CONTEXT_Y"), Joaat("INPUT_MELEE_GRAPPLE"), Joaat("INPUT_HORSE_COMMAND_FOLLOW"),
        Joaat("INPUT_SCRIPT_RUP"), Joaat("INPUT_WEAPON_SPECIAL"),
    };

    static constexpr Hash MouseControls[] = {
        Joaat("INPUT_LOOK_LR"), Joaat("INPUT_LOOK_UD"), Joaat("INPUT_LOOK_UP_ONLY"), Joaat("INPUT_LOOK_DOWN_ONLY"),
        Joaat("INPUT_LOOK_LEFT_ONLY"), Joaat("INPUT_LOOK_RIGHT_ONLY"), Joaat("INPUT_NEXT_CAMERA"),
        Joaat("INPUT_ATTACK"), Joaat("INPUT_ATTACK2"), Joaat("INPUT_AIM"), Joaat("INPUT_HORSE_ATTACK"), Joaat("INPUT_HORSE_ATTACK2"),
        Joaat("INPUT_HORSE_AIM"), Joaat("INPUT_VEH_ATTACK"), Joaat("INPUT_VEH_AIM"), Joaat("INPUT_VEH_PASSENGER_ATTACK"),
        Joaat("INPUT_VEH_PASSENGER_AIM"), Joaat("INPUT_MELEE_MODIFIER"), Joaat("INPUT_INTERACT_LOCKON"), Joaat("INPUT_CONTEXT_LT"),
        Joaat("INPUT_NEXT_WEAPON"), Joaat("INPUT_PREV_WEAPON"), Joaat("INPUT_SELECT_NEXT_WEAPON"), Joaat("INPUT_SELECT_PREV_WEAPON"),
        Joaat("INPUT_SELECT_WEAPON"), Joaat("INPUT_CURSOR_SCROLL_UP"), Joaat("INPUT_CURSOR_SCROLL_DOWN"),
    };

    template <std::size_t Count>
    static void Disable(const Hash (&controls)[Count])
    {
        for (const Hash control : controls)
        {
            PAD::DISABLE_CONTROL_ACTION(PlayerGroup, control, false);
            PAD::DISABLE_CONTROL_ACTION(FrontendGroup, control, false);
        }
    }

    static int s_CursorStyle = 0;

    void Tick(const Request& request)
    {
        const int cursorStyle = request.Menu && request.Mouse && !request.Capture ? request.CursorStyle : 0;
        if (cursorStyle != 0 || s_CursorStyle != 0)
        {
            INTERACTION::SET_MOUSE_CURSOR_STYLE(cursorStyle);
            s_CursorStyle = cursorStyle;
        }

        if (!request.Menu)
            return;

        if (request.Capture)
        {
            PAD::DISABLE_ALL_CONTROL_ACTIONS(PlayerGroup);
            PAD::DISABLE_ALL_CONTROL_ACTIONS(FrontendGroup);
            HUD::DISABLE_FRONTEND_THIS_FRAME();
            return;
        }

        Disable(MenuKeys);
        if (request.MouseKeyX)
            Disable(MouseKeyX);
        if (request.Controller)
        {
            Disable(ControllerButtons);
            if (request.ControllerY)
                Disable(ControllerY);
        }
        if (request.Mouse)
        {
            Disable(MouseControls);
            INTERACTION::SET_MOUSE_CURSOR_THIS_FRAME();
        }
    }
}
