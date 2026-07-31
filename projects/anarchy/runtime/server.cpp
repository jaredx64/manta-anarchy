#include <server.hpp>

#include <core/string.hpp>
#include <core/hashmap.hpp>

#include <manta/console.hpp>
#include <manta/time.hpp>

#include <player.hpp>
#include <gamestate.hpp>
#include <spawnpoints.hpp>
#include <weapons.hpp>
#include <utility.hpp>
#include <chat.hpp>
#include <render.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ASSERT_SERVER_STATE() \
	Assert( Multiplayer::is_server() ); \
	Assert( Multiplayer::server.connected );

#define ASSERT_SERVER_CONNECTION_HANDLE( handle ) \
	Assert( Multiplayer::server.connections.contains( handle ) );

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static Ticker tickerPlayerStates;
static Ticker tickerPlayerSnapshots;
static Ticker tickerScoreboard;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct PlayerPositionSnapshot
{
	float_v3 position;
	float time;
};

static HashMap<NetworkConnectionHandle, List<PlayerPositionSnapshot>> playerPositionSnapshots;
static Timer playerPositionSnapshotsTimer;

static void server_player_position_snapshot( NetworkConnectionHandle handle, float_v3 position )
{
	if( !playerPositionSnapshots.contains( handle ) ) { playerPositionSnapshots[handle].init(); }
	List<PlayerPositionSnapshot> &snapshots = playerPositionSnapshots[handle];

	const float timeCurrent = playerPositionSnapshotsTimer.s();

	for( usize i = 0; i < snapshots.count(); )
	{
		if( timeCurrent - snapshots[i].time > 0.5 ) { snapshots.remove( i ); continue; }
		i++;
	}

	snapshots.add( PlayerPositionSnapshot { position, timeCurrent } );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct PlayerValidationState
{
	Timer timeConnected = Timer { };
	float timeLastChat = 0.0f;
	float timeLastGunshot = 0.0f;
	float timeLastDamage = 0.0f;
};

static HashMap<NetworkConnectionHandle, PlayerValidationState> playerValidationStates;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static CommandHandle CMD_LEVEL;
static CommandHandle CMD_KICK;
static CommandHandle CMD_BAN;
static CommandHandle CMD_BAN_IP;
static CommandHandle CMD_UNBAN_IP;
static CommandHandle CMD_INFO;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void server_player_update_health( NetworkConnectionHandle handle, PlayerState &state )
{
	// Health
	if( state.health < 0.0f )
	{
		GameState::scoreboard_player_update( handle,
			GameState::scoreboard_player_get_kills( handle ),
			GameState::scoreboard_player_get_death( handle ) + 1,
			GameState::scoreboard_player_get_ping( handle ) );

		GameState::gamemode_process_kill( state.lastDamageSource, handle );

		// Revive
		state.health = 0.0f;
		state.alive = false;

		// Send Kill Confirmation
		if( state.lastDamageSource != NetworkConnectionHandle_Null &&
			Players::states.contains( state.lastDamageSource ) )
		{
			Buffer &sendBuffer = Multiplayer::server.sendBuffer;
			sendBuffer.clear();
			sendBuffer.write<NetworkConnectionHandle>( handle );
			sendBuffer.write<PlayerHitType>( state.lastDamageType );
			Multiplayer::server.tcp_send_to( state.lastDamageSource, PacketID_TCP_PlayerKillConfirmation, sendBuffer );

			sendBuffer.clear();
			sendBuffer.write<NetworkConnectionHandle>( state.lastDamageSource );
			Multiplayer::server.tcp_send_to( handle, PacketID_TCP_PlayerKilled, sendBuffer );

			sendBuffer.clear();
			sendBuffer.write<NetworkConnectionHandle>( state.lastDamageSource );
			sendBuffer.write<NetworkConnectionHandle>( handle );
			Multiplayer::server.tcp_send( PacketID_TCP_Killfeed, sendBuffer );
			GameState::killfeed_add( state.lastDamageSource, handle );

			GameState::scoreboard_player_update( state.lastDamageSource,
				GameState::scoreboard_player_get_kills( state.lastDamageSource ) + 1,
				GameState::scoreboard_player_get_death( state.lastDamageSource ),
				GameState::scoreboard_player_get_ping( state.lastDamageSource ) );
		}
	}
}


static bool validate_chat_string( const char *buffer, usize length )
{
	bool foundNull = false;
	int lastCharIndex = -1;

	for( usize i = 0; i < length; i++ )
	{
		unsigned char c = static_cast<unsigned char>( buffer[i] );

		if( !foundNull )
		{
			if( c == '\0' )
			{
				foundNull = true;
				continue;
			}

			if( c < 32 || c > 126 ) { return false; } // Printable ASCII
			if( i == 0 && c == ' ' ) { return false; } // Cannot start with whitespace

			lastCharIndex = static_cast<int>( i );
		}
		else
		{
			if( c != 0 ) { return false; } // Everything after '\0' must be zero
		}
	}

	if( !foundNull ) { return false; } // Must be null terminated
	if( lastCharIndex < 0 ) { return false; } // Must be at least 1 char
	if( lastCharIndex >= 0 && buffer[lastCharIndex] == ' ' ) { return false; } // Cannot end with whitespace

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void connection_register( MultiplayerServer &server, NetworkConnectionHandle handle )
{
	const bool success = Players::register_player( handle );
	if( !success ) { PrintLn( PrintColor_Red, "Registration failure! (%u)", handle ); return; }

	Server::send_gamestate_to( handle );
	Server::send_gamemode_to( handle );
	GameState::scoreboard_player_register( handle );

	Multiplayer::Username username;
	snprintf( username.cstr, sizeof( username.cstr ), "%s", server.connections[handle].username );
	Multiplayer::usernames.set( handle, username );
	PrintLn( PrintColor_Magenta, "%s connected! (%u)", username.cstr, handle );

	PlayerValidationState playerValidationState = PlayerValidationState { };
	playerValidationState.timeConnected.start();
	playerValidationStates.set( handle, playerValidationState );

	static int counter = 0;
	Players::get_player_state( handle ).team = counter % 2 ? PlayerTeam_A : PlayerTeam_B;
	counter++;

	Server::send_usernames_to( handle );
	Server::send_player_connection( handle );
	Server::player_respawn( handle );
}


static void connection_release( MultiplayerServer &server, NetworkConnectionHandle handle )
{
	GameState::scoreboard_player_release( handle );

	Buffer &sendBuffer = server.sendBuffer;
	sendBuffer.clear();
	sendBuffer.write<NetworkConnectionHandle>( handle );
	server.tcp_send( PacketID_TCP_PlayerDisconnect, sendBuffer );

	Server::send_player_disconnection( handle );

	const char *username = Multiplayer::usernames.contains( handle ) ?
		Multiplayer::usernames[handle].cstr : "unknown";
	PrintLn( PrintColor_Yellow, "%s disconnected! (%u)", username, handle );

	Multiplayer::usernames.remove( handle );
	Players::states.remove( handle );
	Players::positions.remove( handle );

	// TODO: Temporary
	if( playerPositionSnapshots.contains( handle ) )
	{
		playerPositionSnapshots[handle].free();
		playerPositionSnapshots.remove( handle );
	}

	playerValidationStates.remove( handle );
}


static void server_handle_receive_tcp( MultiplayerServer &server, Connection &connection, PacketID_TCP packetID, Buffer &buffer )
{
	switch( packetID )
	{
		default: return;

		case PacketID_TCP_Chat:
		{
			static char message[CHATBOX_MESSAGE_LENGTH];
			if( !buffer.try_read_bytes( message, CHATBOX_MESSAGE_LENGTH ) ) { return; }
			if( !validate_chat_string( message, CHATBOX_MESSAGE_LENGTH ) )
			{
				Server::player_kick( connection.handle, DisconnectReason_Suspicious,
					"Suspicious: corrupt chat message string" );
				return;
			}
			message[CHATBOX_MESSAGE_LENGTH - 1] = '\0';

			float timeClient;
			if( !buffer.try_read<float>( timeClient ) ) { return; }

			// Validate Chat Time
			const ValidationState validationStateTime = Server::validate_chat_time(
				connection.handle, timeClient );
			if( validationStateTime == ValidationState_Fail ) { return; }
			if( validationStateTime == ValidationState_Suspicious )
			{
				Server::player_kick( connection.handle, DisconnectReason_Suspicious,
					"Suspicious: send chat messages too quickly" );
				return;
			}

			Chat::add_message( connection.handle, message, c_white );
			Server::send_packet_chat( connection.handle, message );
		}
		break;

		case PacketID_TCP_PlayerDamage:
		{
			NetworkConnectionHandle handleDestination;
			if( !buffer.try_read<NetworkConnectionHandle>( handleDestination ) ) { return; }

			float_v3 positionSource;
			if( !buffer.try_read<float_v3>( positionSource ) ) { return; }

			float_v3 positionDestination;
			if( !buffer.try_read<float_v3>( positionDestination ) ) { return; }

			PlayerHitType hitType;
			if( !buffer.try_read<PlayerHitType>( hitType ) ) { return; }

			WeaponType weaponType;
			if( !buffer.try_read<WeaponType>( weaponType ) ) { return; }

			float timeClient;
			if( !buffer.try_read<float>( timeClient ) ) { return; }

			if( weaponType >= WEAPONTYPE_COUNT ) { return; }
			if( handleDestination == connection.handle ) { return; }

			// Validate Shot Time
			const ValidationState validationStateTime = Server::validate_damage_time(
				connection.handle, weaponType, timeClient );
			if( validationStateTime == ValidationState_Fail ) { return; }
			if( validationStateTime == ValidationState_Suspicious )
			{
				Server::player_kick( connection.handle, DisconnectReason_Suspicious,
					"Suspicious: validate_damage_time" );
				return;
			}

			// Validate Shot Ray
			const ValidationState validationStateRay = Server::validate_gunshot_ray(
				connection.handle, handleDestination, positionSource, positionDestination, hitType );
			if( validationStateRay == ValidationState_Fail ) { return; }
			if( validationStateRay == ValidationState_Suspicious )
			{
				Server::player_kick( connection.handle, DisconnectReason_Suspicious,
					"Suspicious: validate_gunshot_ray" );
				return;
			}

			// Ensure players are enemies
			if( !Players::players_are_hostile( connection.handle, handleDestination ) )
			{
				Server::player_kick( connection.handle, DisconnectReason_Suspicious,
					"Suspicious: players_are_hostile" );
				return;
			}

			// Apply Damage
			const float headshotMultiplier = hitType == PlayerHitType_Head ? 2.5f : 1.0f;
			PlayerState &playerStateSource = Players::states[connection.handle];
			PlayerState &playerStateDestination = Players::states[handleDestination];
			if( playerStateSource.alive && playerStateDestination.alive )
			{
				playerStateDestination.health -= Weapons::weapon_get_info( weaponType ).fireDamage * headshotMultiplier;
				playerStateDestination.lastDamageSource = connection.handle;
				playerStateDestination.lastDamageType = hitType;
				server_player_update_health( handleDestination, playerStateDestination );

				// Send Damage
				Buffer &sendBuffer = server.sendBuffer;
				sendBuffer.clear();
				sendBuffer.write<NetworkConnectionHandle>( connection.handle );
				sendBuffer.write<float_v3>( float_v3_normalize( positionDestination - positionSource ) );
				server.tcp_send_to( handleDestination, PacketID_TCP_PlayerDamage, sendBuffer );
			}
		}
		return;

		case PacketID_TCP_PlayerRespawn:
		{
			if( !Players::states.contains( connection.handle ) ) { return; }
			if( Players::states[connection.handle].alive ) { return; }
			Server::player_respawn( connection.handle );
		}
		return;

		// ...
	}
}


static void server_handle_receive_udp( MultiplayerServer &server, Connection &connection, PacketID_UDP packetID, Buffer &buffer )
{
	switch( packetID )
	{
		default: return;

		case PacketID_UDP_PlayerInput:
		{
			if( !Players::states.contains( connection.handle ) ) { return; }

			PlayerInput input;
			if( !buffer.try_read<PlayerInput>( input ) ) { return; }

			if( is_nan( input.yaw ) || input.yaw < -360.0f || input.yaw > 720.0f )
			{
				Server::player_kick( connection.handle, DisconnectReason_Suspicious,
					"Suspicious: unexpected yaw" );
				return;
			}

			if( is_nan( input.pitch ) || input.pitch < -90.0f || input.pitch > 90.0f )
			{
				Server::player_kick( connection.handle, DisconnectReason_Suspicious,
					"Suspicious: unexpected pitch" );
				return;
			}

			if( !vector_is_finite( input.position ) || !vector_is_finite( input.vectorForward ) )
			{
				Server::player_kick( connection.handle, DisconnectReason_Suspicious,
					"Suspicious: unexpected position" );
				return;
			}

			Players::states[connection.handle].input = input;
		}
		return;

		case PacketID_UDP_Gunshot:
		{
			float_v3 position;
			if( !buffer.try_read<float_v3>( position ) ) { return; }

			float_v3 direction;
			if( !buffer.try_read<float_v3>( direction ) ) { return; }

			WeaponType weaponType;
			if( !buffer.try_read<WeaponType>( weaponType ) ) { return; }

			float timeClient;
			if( !buffer.try_read<float>( timeClient ) ) { return; }

			if( weaponType >= WEAPONTYPE_COUNT ) { return; }
			if( !vector_is_finite( position ) || !vector_is_finite( direction ) ) { return; }

			// Validate Alive
			if( !Players::states.contains( connection.handle ) ) { return; }
			if( !Players::states[connection.handle].alive ) { return; }

			// Validate Shot Time
			const ValidationState validationStateTime = Server::validate_gunshot_time(
				connection.handle, weaponType, timeClient );
			if( validationStateTime == ValidationState_Fail ) { return; }
			if( validationStateTime == ValidationState_Suspicious )
			{
				Server::player_kick( connection.handle, DisconnectReason_Suspicious,
					"Suspicious: validate_gunshot_time" );
				return;
			}

			Weapons::fire_weapon_remote( position, direction, weaponType );

			for( auto &p : Players::states )
			{
				if( p.key == connection.handle ) { continue; }
				Buffer &sendBuffer = server.sendBuffer;
				sendBuffer.clear();
				sendBuffer.write<float_v3>( position );
				sendBuffer.write<float_v3>( direction );
				sendBuffer.write<WeaponType>( weaponType );
				Multiplayer::server.udp_send_to( p.key, PacketID_UDP_Gunshot, sendBuffer );
			}
		}
		return;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Server::init()
{
	Assert( Multiplayer::state == MultiplayerState_Null );

	CMD_LEVEL = Console::command_init( "level <id>", "Load a specific level", CONSOLE_COMMAND_LAMBDA
		{
			const u32 levelID = Console::get_parameter_u32( 0 );

			if( levelID < LEVELID_COUNT )
			{
				GameState::level_goto( levelID );
				Console::Log( c_lime, "level %u", levelID );
			}
			else
			{
				Console::Log( c_red, "Unknown level id: %u", levelID );
			}
		} );

	CMD_KICK = Console::command_init( "kick <player>", "Kick a player from the server", CONSOLE_COMMAND_LAMBDA
		{
			NetworkConnectionHandle handle = Console::get_parameter_u32( 0, NetworkConnectionHandle_Null );
			const char *username = Console::get_parameter_string( 0, "" );

			if( Server::player_kick( handle ) )
			{
				// Try Kick Handle
				Console::Log( c_lime, "Kicked connection %u", handle );
				return;
			}
			else if( username[0] != '\0' )
			{
				// Try Kick Username
				for( const auto &c : Multiplayer::server.connections )
				{
					if( streq_case_insensitive( username, c.value.username ) )
					{
						const bool success = Server::player_kick( c.key );
						Console::Log( success ? c_lime : c_red,
							success ? "Kicked '%s' (%u)" : "Kick: failed to kick '%s' (%u)",
							c.value.username, c.key );
						return;
					}
				}
			}

			// Fail: Print Kick options
			char kickCommand[256];
			for( const auto &c : Multiplayer::server.connections )
			{
				snprintf( kickCommand, sizeof( kickCommand ), "kick %u", c.key );
				Console::LogCommand( c_white, kickCommand, "> '%s' (%u)", c.value.username, c.key );
			}
			Console::Log( c_white, "Kick Connections:" );
		} );

	CMD_BAN = Console::command_init( "ban <player>", "Ban a player from the server", CONSOLE_COMMAND_LAMBDA
		{
			NetworkConnectionHandle handle = Console::get_parameter_u32( 0, NetworkConnectionHandle_Null );
			const char *username = Console::get_parameter_string( 0, "" );

			if( Server::player_ban( handle ) )
			{
				// Try Ban Handle
				Console::Log( c_lime, "Banned connection %u", handle );
				return;
			}
			else if( username && username[0] != '\0' )
			{
				// Try Ban Username
				for( const auto &c : Multiplayer::server.connections )
				{
					if( streq_case_insensitive( username, c.value.username ) )
					{
						const bool success = Server::player_ban( c.key );
						Console::Log( success ? c_lime : c_red,
							success ? "Banned '%s' (%u)" : "Ban: failed to ban '%s' (%u)",
							c.value.username, c.key );
						return;
					}
				}
			}

			// Fail: Print Ban options
			char kickCommand[256];
			for( const auto &c : Multiplayer::server.connections )
			{
				snprintf( kickCommand, sizeof( kickCommand ), "ban %u", c.key );
				Console::LogCommand( c_white, kickCommand, "> '%s' (%u)", c.value.username, c.key );
			}
			Console::Log( c_white, "Ban Connections:" );
		} );

	CMD_BAN_IP = Console::command_init( "ban-ip <ip>", "Ban an ip from the server", CONSOLE_COMMAND_LAMBDA
		{
			const char *ip = Console::get_parameter_string( 0, "" );
			if( !ip || ip[0] == '\0' ) { return; }
			Server::player_ban_ip( ip );
			Console::Log( c_lime, "Banned ip '%s'", ip );
		} );

	CMD_UNBAN_IP = Console::command_init( "unban-ip <ip>", "Unban an ip from the server", CONSOLE_COMMAND_LAMBDA
		{
			const char *ip = Console::get_parameter_string( 0, "" );
			if( !ip || ip[0] == '\0' ) { return; }
			if( Server::player_unban_ip( ip ) )
			{
				Console::Log( c_lime, "Unbanned ip '%s'", ip );
			}
			else
			{
				char unbanCommand[256];
				for( const NetworkIP &ips : Multiplayer::server.bans )
				{
					snprintf( unbanCommand, sizeof( unbanCommand ), "unban-ip %s", ips.cstr() );
					Console::LogCommand( c_white, unbanCommand, "> unban-ip %s", ips.cstr() );
				}
				Console::Log( c_white, "IP '%s' isn't banned. Options:", ip );
			}
		} );

	CMD_INFO = Console::command_init( "info", "Print server info", CONSOLE_COMMAND_LAMBDA
		{
			char usernames[1024] = { '\0' };
			for( const auto &kv : Multiplayer::server.connections )
			{
				strappend( usernames, "'" );
				strappend( usernames, kv.value.username );
				strappend( usernames, "' " );
			}

			PrintLn( PrintColor_Yellow, "\nServer Info: " );
			PrintLn( PrintColor_Yellow, " - Connections: %llu / 32", Multiplayer::server.connections.count() );
			PrintLn( PrintColor_Yellow, " - Usernames: %s", usernames );
			PrintLn( "\n" );

			Console::Log( c_yellow, " - Usernames: %s", usernames );
			Console::Log( c_yellow, " - Connections: %llu / 32", Multiplayer::server.connections.count() );
			Console::Log( c_yellow, "Server Info: " );
		} );

	Multiplayer::usernames.clear();

	Multiplayer::server.callbackOnConnectionEstablished = connection_register;
	Multiplayer::server.callbackOnConnectionDisconnect = connection_release;
	Multiplayer::server.callbackOnReceiveTCP = server_handle_receive_tcp;
	Multiplayer::server.callbackOnReceiveUDP = server_handle_receive_udp;
	Multiplayer::server.init( Multiplayer::hostPort, 32 );

	if( !Multiplayer::server.connect() )
	{
		Multiplayer::server.free();
		Multiplayer::state = MultiplayerState_Null;
		return false;
	}

	playerValidationStates.init();
	playerPositionSnapshots.init();
	playerPositionSnapshotsTimer.start();

	Multiplayer::state = MultiplayerState_Server;
	return true;
}


bool Server::free()
{
	Assert( Multiplayer::state == MultiplayerState_Server );

	Multiplayer::server.disconnect();
	Multiplayer::server.free();

	Console::command_free( CMD_INFO );
	Console::command_free( CMD_UNBAN_IP );
	Console::command_free( CMD_BAN_IP );
	Console::command_free( CMD_BAN );
	Console::command_free( CMD_KICK );
	Console::command_free( CMD_LEVEL );

	for( auto &kv : playerPositionSnapshots ) { kv.value.free(); }
	playerPositionSnapshots.free();
	playerValidationStates.free();

	Multiplayer::state = MultiplayerState_Null;
	return true;
}


void Server::update( const Delta delta )
{
	ASSERT_SERVER_STATE();
	Multiplayer::server.update( delta );
	if( !Multiplayer::is_server() ) { return; }

	// Player States
	if( tickerPlayerStates.tick( 1000.0 / 30.0 ) )
	{
		Multiplayer::server.sendBuffer.clear();
		Multiplayer::server.sendBuffer.write<u32>( static_cast<u32>( Players::states.count() ) );
		for( const auto &state : Players::states )
		{
			Multiplayer::server.sendBuffer.write<NetworkConnectionHandle>( state.key );
			Multiplayer::server.sendBuffer.write<PlayerState>( state.value );

			//if( tickerPlayerSnapshots.tick( 1000.0 / 10.0 ) )
			{
				const double_v3 &p = state.value.input.position;
				server_player_position_snapshot( state.key, float_v3 { p.x, p.y, p.z } );
			}
		}
		Multiplayer::server.udp_send( PacketID_UDP_PlayerState, Multiplayer::server.sendBuffer );
	}

	// Scoreboard
	if( tickerScoreboard.tick( 1000.0 / 3.0 ) )
	{
		Server::send_scoreboard();
	}

	// Detect Player Death
	for( auto &p : Players::states )
	{
		const NetworkConnectionHandle handle = p.key;
		PlayerState &state = p.value;
		server_player_update_health( handle, state );
		state.health = clamp( state.health + 0.05 * delta, 0.0, 1.0 );
	}

	GameState::gamemode_update( delta );
	GameState::update_server( delta );
}


void Server::update_debug( const Delta delta )
{
	ASSERT_SERVER_STATE();
	// ...
}


void Server::draw( Delta delta )
{
	ASSERT_SERVER_STATE();
	// ...
}


void Server::draw_debug( Delta delta )
{
	ASSERT_SERVER_STATE();
	for( const auto &kv : playerPositionSnapshots )
	{
		const List<PlayerPositionSnapshot> &snapshots = kv.value;

		for( int i = ( snapshots.count() - 1 ); i > 0; i-- )
		{
			const PlayerPositionSnapshot &snapshotA = snapshots[i - 0];
			const PlayerPositionSnapshot &snapshotB = snapshots[i - 1];
			draw_capsule_3d(
				snapshotA.position - float_v3 { 0.0, 0.0, 5.0f },
				snapshotB.position - float_v3 { 0.0, 0.0, 5.0f },
				8.0f, Color { 255, 0, 0, 25 }, true, false );
		}

		for( int i = ( snapshots.count() - 1 ); i > 0; i-- )
		{
			const PlayerPositionSnapshot &snapshotA = snapshots[i - 0];
			const PlayerPositionSnapshot &snapshotB = snapshots[i - 1];
			draw_capsule_3d(
				snapshotA.position - float_v3 { 0.0, 0.0, 0.0f },
				snapshotB.position - float_v3 { 0.0, 0.0, 0.0f },
				2.0f, Color { 0, 255, 0, 50 }, true, false );
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Validation

static bool validate_timestamp( const float timeServer, const float timeClient, const float timePrevious )
{
	if( timeClient < 0.0f ) { return false; }
	if( timeClient > timeServer ) { return false; }
	if( fabsf( timeServer - timeClient ) > 1.0f ) { return false; }
	if( timeClient < timePrevious ) { return false; }
	return true;
}


ValidationState Server::validate_chat_time( NetworkConnectionHandle handle, float timeClient )
{
	if( !playerValidationStates.contains( handle ) ) { return ValidationState_Fail; }
	PlayerValidationState &validationState = playerValidationStates[handle];
	const float timeServer = validationState.timeConnected.s();
	float &timePrevious = validationState.timeLastChat;

	if( !validate_timestamp( timeServer, timeClient, timePrevious ) ) { return ValidationState_Suspicious; }

	// If this if the first chat, always allow it
	if( timePrevious == 0.0f )
	{
		timePrevious = timeClient;
		return ValidationState_Success;
	}

	// Otherwise, validate based on chat cooldown
	if( timeClient < timePrevious + 1.0f ) { return ValidationState_Suspicious; }

	// Success
	timePrevious = timeClient;
	return ValidationState_Success;
}


ValidationState Server::validate_damage_time( NetworkConnectionHandle handle,
	WeaponType weaponType, float timeClient )
{
	if( !playerValidationStates.contains( handle ) ) { return ValidationState_Fail; }
	PlayerValidationState &validationState = playerValidationStates[handle];
	const float timeServer = validationState.timeConnected.s();
	float &timePrevious = validationState.timeLastDamage;

	if( !validate_timestamp( timeServer, timeClient, timePrevious ) ) { return ValidationState_Suspicious; }

	// If this if the first shot, always allow it
	if( timePrevious == 0.0f )
	{
		timePrevious = timeClient;
		return ValidationState_Success;
	}

	// Otherwise, validate based on weapon fire rate expectations
	if( weaponType < 0 || weaponType >= WEAPONTYPE_COUNT ) { return ValidationState_Suspicious; }
	const WeaponInfo &weaponInfo = Weapons::weapon_get_info( weaponType );
	if( timeClient < timePrevious + weaponInfo.fireRateMS * 0.001f ) { return ValidationState_Suspicious; }

	// Success
	timePrevious = timeClient;
	return ValidationState_Success;
}


ValidationState Server::validate_gunshot_time( NetworkConnectionHandle handle,
	WeaponType weaponType, float timeClient )
{
	if( !playerValidationStates.contains( handle ) ) { return ValidationState_Fail; }
	PlayerValidationState &validationState = playerValidationStates[handle];
	const float timeServer = validationState.timeConnected.s();
	float &timePrevious = validationState.timeLastGunshot;

	if( !validate_timestamp( timeServer, timeClient, timePrevious ) ) { return ValidationState_Suspicious; }

	// If this if the first shot, always allow it
	if( timePrevious == 0.0f )
	{
		timePrevious = timeClient;
		return ValidationState_Success;
	}

	// Otherwise, validate based on weapon fire rate expectations
	if( weaponType < 0 || weaponType >= WEAPONTYPE_COUNT ) { return ValidationState_Suspicious; }
	const WeaponInfo &weaponInfo = Weapons::weapon_get_info( weaponType );
	if( timeClient < timePrevious + weaponInfo.fireRateMS * 0.001f ) { return ValidationState_Suspicious; }

	// Success
	timePrevious = timeClient;
	return ValidationState_Success;
}


ValidationState Server::validate_gunshot_ray(
	NetworkConnectionHandle handleSource, NetworkConnectionHandle handleDestination,
	const float_v3 &positionSource, const float_v3 &positionDestination, PlayerHitType hitType )
{
	ASSERT_SERVER_STATE();

	if( !Players::states.contains( handleSource ) ) { return ValidationState_Fail; }
	if( !Players::states.contains( handleDestination ) ) { return ValidationState_Fail; }
	if( !playerPositionSnapshots.contains( handleSource ) ) { return ValidationState_Fail; }
	const List<PlayerPositionSnapshot> &snapshotsSource = playerPositionSnapshots[handleSource];
	if( !playerPositionSnapshots.contains( handleDestination ) ) { return ValidationState_Fail; }
	const List<PlayerPositionSnapshot> &snapshotsDestination = playerPositionSnapshots[handleDestination];
	if( hitType >= PLAYERHITTYPE_COUNT || hitType == PlayerHitType_None ) { return ValidationState_Suspicious; }
	if( !vector_is_finite( positionSource ) || !vector_is_finite( positionDestination ) )
	{
		return ValidationState_Suspicious;
	}

	static float_v3 capsuleOffset[PLAYERHITTYPE_COUNT] =
	{
		float_v3 { 0.0f, 0.0f, 0.0f }, // PlayerHitType_None
		float_v3 { 0.0f, 0.0f, -5.0f }, // PlayerHitType_Body
		float_v3 { 0.0f, 0.0f, 0.0f }, // PlayerHitType_Head
	};

	static float capsuleRadius[PLAYERHITTYPE_COUNT] =
	{
		8.0f, // PlayerHitType_None
		8.0f, // PlayerHitType_Body
		2.0f, // PlayerHitType_Head
	};

	// Validate Level Collision
	const float rayLength = float_v3_distance( positionSource, positionDestination );
	if( rayLength < 1e-4f ) { return ValidationState_Suspicious; }
	const float_v3 rayDirection = float_v3_divide( positionDestination - positionSource, rayLength );
	const float_r3 rayGunshot = float_r3 { positionSource, rayDirection };
	float_r3::hit hitLevel;
	level.collision.raycast_partitions( rayGunshot, hitLevel );
	if( hitLevel.distance < rayLength ) { return ValidationState_Suspicious; }

	// Validate Source Positions
	bool positionSourceValid = false;
	for( int i = static_cast<int>( snapshotsSource.count() - 1 ); i > 0; i-- )
	{
		const float_v3 position1 = snapshotsSource[i - 0].position + capsuleOffset[PlayerHitType_None];
		const float_v3 position2 = snapshotsSource[i - 1].position + capsuleOffset[PlayerHitType_None];

		if( capsule_contains_point( positionSource, position1, position2, capsuleRadius[PlayerHitType_None] ) )
		{
			positionSourceValid = true;
			break;
		}
	}
	if( !positionSourceValid ) { PrintLn( "src fail" ); return ValidationState_Fail; }

	bool positionDestinationValid = false;
	for( int i = static_cast<int>( snapshotsDestination.count() - 1 ); i > 0; i-- )
	{
		const float_v3 position1 = snapshotsDestination[i - 0].position + capsuleOffset[hitType];
		const float_v3 position2 = snapshotsDestination[i - 1].position + capsuleOffset[hitType];

		if( capsule_contains_point( positionDestination, position1, position2, capsuleRadius[hitType] ) )
		{
			positionDestinationValid = true;
			break;
		}
	}
	if( !positionDestinationValid ) { PrintLn( "dst fail" ); return ValidationState_Fail; }

	return ValidationState_Success;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Server::player_kick( NetworkConnectionHandle handle, DisconnectReason reason, const char *log )
{
	if( log != nullptr && log[0] != '\0' ) { PrintLn( PrintColor_Red, "KICKED (%u) - %s", handle, log ); }
	return Multiplayer::server.connection_disconnect( handle, reason );
}


bool Server::player_ban( NetworkConnectionHandle handle )
{
	return Multiplayer::server.ban_connection( handle );
}


bool Server::player_ban_ip( const char *ip )
{
	return Multiplayer::server.ban_ip( ip );
}


bool Server::player_unban_ip( const char *ip )
{
	return Multiplayer::server.unban_ip( ip );
}


void Server::player_respawn( NetworkConnectionHandle handle )
{
	ASSERT_SERVER_CONNECTION_HANDLE( handle );

	PlayerState &state = Players::get_player_state( handle );
	state.alive = true;
	state.health = 1.0f;

	Spawnpoint spawnpoint = spawnpoint_choose_random( handle );
	state.input.position = spawnpoint.position;

	Buffer &sendBuffer = Multiplayer::server.sendBuffer;
	sendBuffer.clear();
	sendBuffer.write<float_v3>( spawnpoint.position );
	sendBuffer.write<float>( spawnpoint.yaw );
	Multiplayer::server.tcp_send_to( handle, PacketID_TCP_PlayerRespawn, sendBuffer );
}


void Server::send_usernames_to( NetworkConnectionHandle handle )
{
	ASSERT_SERVER_STATE();
	ASSERT_SERVER_CONNECTION_HANDLE( handle );

	Buffer &sendBuffer = Multiplayer::server.sendBuffer;
	sendBuffer.clear();
	sendBuffer.write<usize>( Multiplayer::server.connections.count() );
	for( const auto &c : Multiplayer::server.connections )
	{
		sendBuffer.write<NetworkConnectionHandle>( c.key );
		sendBuffer.write( c.value.username, USERNAME_LENGTH );
	}
	Multiplayer::server.tcp_send_to( handle, PacketID_TCP_Usernames, sendBuffer );
}


void Server::send_player_connection( NetworkConnectionHandle handle )
{
	ASSERT_SERVER_STATE();
	ASSERT_SERVER_CONNECTION_HANDLE( handle );

	Buffer &sendBuffer = Multiplayer::server.sendBuffer;
	sendBuffer.clear();
	sendBuffer.write<NetworkConnectionHandle>( handle );
	sendBuffer.write( Multiplayer::server.connections[handle].username, USERNAME_LENGTH );
	Multiplayer::server.tcp_send( PacketID_TCP_Connection, sendBuffer );
}


void Server::send_player_disconnection( NetworkConnectionHandle handle )
{
	ASSERT_SERVER_STATE();
	Buffer &sendBuffer = Multiplayer::server.sendBuffer;
	sendBuffer.clear();
	sendBuffer.write<NetworkConnectionHandle>( handle );
	Multiplayer::server.tcp_send( PacketID_TCP_Disconnection, sendBuffer );
}


void Server::send_gamestate_to( NetworkConnectionHandle handle )
{
	ASSERT_SERVER_STATE();
	Buffer &sendBuffer = Multiplayer::server.sendBuffer;
	sendBuffer.clear();
	sendBuffer.write<LevelID>( GameState::levelID );
	Multiplayer::server.tcp_send_to( handle, PacketID_TCP_GameStateUpdate, sendBuffer );
}


void Server::send_gamemode_to( NetworkConnectionHandle handle )
{
	ASSERT_SERVER_STATE();
	Buffer &sendBuffer = Multiplayer::server.sendBuffer;
	sendBuffer.clear();
	sendBuffer.write<GameModeState>( GameState::gamemode );
	Multiplayer::server.tcp_send_to( handle, PacketID_TCP_GameModeUpdate, sendBuffer );
}


void Server::send_scoreboard()
{
	ASSERT_SERVER_STATE();
	Multiplayer::server.sendBuffer.clear();
	Multiplayer::server.sendBuffer.write<u32>( static_cast<u32>( GameState::scoreboard.count() ) );
	for( auto &s : GameState::scoreboard )
	{
		s.value.ping = Multiplayer::server.connections.contains( s.key ) ?
			static_cast<int>( Multiplayer::server.connections.get( s.key ).ping ) : 0;
		Multiplayer::server.sendBuffer.write<NetworkConnectionHandle>( s.key );
		Multiplayer::server.sendBuffer.write<Score>( s.value );
	}
	Multiplayer::server.tcp_send( PacketID_TCP_Scoreboard, Multiplayer::server.sendBuffer );
}


void Server::send_packet_chat( NetworkConnectionHandle handle, const char *message )
{
	ASSERT_SERVER_STATE();

	Buffer &sendBuffer = Multiplayer::server.sendBuffer;
	sendBuffer.clear();
	sendBuffer.write<NetworkConnectionHandle>( handle );
	sendBuffer.write( message, CHATBOX_MESSAGE_LENGTH );
	Multiplayer::server.tcp_send( PacketID_TCP_Chat, sendBuffer );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////