#pragma once

#include <core/types.hpp>

#include <manta/text.hpp>
#include <manta/network.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CHATBOX_MESSAGE_LENGTH ( 512 )

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Chat
{
	extern bool init();
	extern bool free();

	extern void clear();

	extern void update( Delta delta );
	extern void draw( Delta delta );

	extern void input_process();
	extern void input_begin();
	extern void input_end();
	extern void input_draw( int x, int y, Delta delta );
	extern bool input_is_active();

	extern void add_message( NetworkConnectionHandle handle, const char *message, Color color );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////