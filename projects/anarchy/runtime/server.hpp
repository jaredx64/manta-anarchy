#pragma once

#include <multiplayer.hpp>
#include <types.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// System

namespace Server
{
	extern bool init();
	extern bool free();

	extern void update( Delta delta );
	extern void update_debug( Delta delta );
	extern void draw( Delta delta );
	extern void draw_debug( Delta delta );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Validation

namespace Server
{
	extern ValidationState validate_chat_time( NetworkConnectionHandle handle, float timeClient );

	extern ValidationState validate_damage_time( NetworkConnectionHandle handle,
		WeaponType weaponType, float timeClient );

	extern ValidationState validate_gunshot_time( NetworkConnectionHandle handle,
		WeaponType weaponType, float timeClient );

	extern ValidationState validate_gunshot_ray(
		NetworkConnectionHandle handleSource, NetworkConnectionHandle handleDestination,
		const float_v3 &positionSource, const float_v3 &positionDestination, PlayerHitType hitType );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Outgoing Packets

namespace Server
{
	extern bool player_kick( NetworkConnectionHandle handle,
		DisconnectReason reason = DisconnectReason_Kicked, const char *log = nullptr );
	extern bool player_ban( NetworkConnectionHandle handle );
	extern bool player_ban_ip( const char *ip );
	extern bool player_unban_ip( const char *ip );
	extern void player_respawn( NetworkConnectionHandle handle );

	extern void send_usernames_to( NetworkConnectionHandle handle );
	extern void send_player_connection( NetworkConnectionHandle handle );
	extern void send_player_disconnection( NetworkConnectionHandle handle );

	extern void send_gamestate_to( NetworkConnectionHandle handle );
	extern void send_gamemode_to( NetworkConnectionHandle handle );
	extern void send_scoreboard();

	extern void send_packet_chat( NetworkConnectionHandle handle, const char *message );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Incoming Packets


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////