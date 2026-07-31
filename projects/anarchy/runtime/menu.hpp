#pragma once

#include <core/types.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum_type( MenuState, u32 )
{
	MenuState_None,
	MenuState_Exit,
	MenuState_Login,
	MenuState_Main,
	MenuState_Error,
	MenuState_Options,
	MenuState_Statistics,
	MenuState_Servers,
	MenuState_Lobby,
	MenuState_Loadout,
	MenuState_Loading,
	// ...
	MENUSTATE_COUNT,
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Menu
{
	extern bool init();
	extern bool free();

	extern void update( Delta delta );
	extern void draw( Delta delta );

	extern void state_goto( MenuState state );
	extern void state_goto_previous();
	extern MenuState get_state();

	extern void clear_state_history();

	extern char inputMainUsernameContents[256];
	extern char inputMainIPPortContents[256];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////