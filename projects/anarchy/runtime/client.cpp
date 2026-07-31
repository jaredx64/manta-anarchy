#include <client.hpp>

#include <core/debug.hpp>

#include <manta/time.hpp>
#include <manta/console.hpp>
#include <manta/engine.hpp>
#include <manta/random.hpp>

#include <player.hpp>
#include <render.hpp>
#include <camera.hpp>
#include <movement.hpp>
#include <audio.hpp>
#include <weapons.hpp>
#include <gamestate.hpp>
#include <menu.hpp>
#include <chat.hpp>
#include <utility.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ASSERT_CLIENT_STATE() \
	Assert( Multiplayer::is_client() ); \
	Assert( Multiplayer::client.connected );

#define ASSERT_CLIENT_HANDLE() \
	Assert( Multiplayer::client.handle != NetworkConnectionHandle_Null )

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static Ticker positionTicker;
static Random random;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void client_handle_disconnect( MultiplayerClient &client )
{
	Client::free();
	Players::states.clear(); // TODO: Temporary
	Players::positions.clear(); // TODO: Temporary
	Menu::state_goto( MenuState_Error );
	Menu::clear_state_history();
}


static void client_handle_receive_tcp( MultiplayerClient &client, PacketID_TCP packetID, Buffer &buffer )
{
	switch( packetID )
	{
		default: PrintLn( PrintColor_Red, "Unknown Packet: %u", packetID ); return;

		case PacketID_TCP_Chat:
		{
			NetworkConnectionHandle handle;
			if( !buffer.try_read<NetworkConnectionHandle>( handle ) ) { return; }

			static char message[CHATBOX_MESSAGE_LENGTH];
			if( !buffer.try_read_bytes( message, CHATBOX_MESSAGE_LENGTH ) ) { return; }
			message[CHATBOX_MESSAGE_LENGTH - 1] = '\0';

			Chat::add_message( handle, message, c_white );
		}
		break;

		case PacketID_TCP_Usernames:
		{
			usize count;
			if( !buffer.try_read<usize>( count ) ) { return; }

			Multiplayer::usernames.clear();

			for( usize i = 0; i < count; i++ )
			{
				NetworkConnectionHandle handle;
				if( !buffer.try_read<NetworkConnectionHandle>( handle ) ) { return; }

				Multiplayer::Username username;
				if( !buffer.try_read_bytes( username.cstr, USERNAME_LENGTH ) ) { return; }
				username.cstr[USERNAME_LENGTH - 1] = '\0';

				Multiplayer::usernames.set( handle, username );
			}
		}
		return;

		case PacketID_TCP_Connection:
		{
			NetworkConnectionHandle handle;
			if( !buffer.try_read<NetworkConnectionHandle>( handle ) ) { return; }

			Multiplayer::Username username;
			if( !buffer.try_read_bytes( username.cstr, USERNAME_LENGTH ) ) { return; }
			username.cstr[USERNAME_LENGTH - 1] = '\0';

			Multiplayer::usernames.set( handle, username );
			if( handle == Multiplayer::local_handle() ) { return; }

			char message[CHATBOX_MESSAGE_LENGTH];
			snprintf( message, sizeof( message ), "%s connected!", username.cstr );
			Chat::add_message( NetworkConnectionHandle_Null, message, c_yellow );
		}
		return;

		case PacketID_TCP_Disconnection:
		{
			NetworkConnectionHandle handle;
			if( !buffer.try_read<NetworkConnectionHandle>( handle ) ) { return; }

			if( !Multiplayer::usernames.contains( handle ) ) { return; }
			if( handle == Multiplayer::local_handle() ) { return; }

			char message[CHATBOX_MESSAGE_LENGTH];
			snprintf( message, sizeof( message ), "%s disconnected!", Multiplayer::usernames[handle].cstr );
			Chat::add_message( NetworkConnectionHandle_Null, message, c_yellow );
		}
		return;

		case PacketID_TCP_GameStateUpdate:
		{
			LevelID levelType;
			if( !buffer.try_read<LevelID>( levelType ) ) { return; }

			GameState::level_goto( levelType );
		}
		return;

		case PacketID_TCP_GameModeUpdate:
		{
			GameModeState state;
			if( !buffer.try_read<GameModeState>( state ) ) { return; }
			GameState::gamemode = state;
		}
		return;

		case PacketID_TCP_Killfeed:
		{
			NetworkConnectionHandle killer;
			if( !buffer.try_read<NetworkConnectionHandle>( killer ) ) { return; }

			NetworkConnectionHandle victim;
			if( !buffer.try_read<NetworkConnectionHandle>( victim ) ) { return; }

			GameState::killfeed_add( killer, victim );
		}
		return;

		case PacketID_TCP_Scoreboard:
		{
			u32 count;
			if( !buffer.try_read<u32>( count ) ) { return; }

			GameState::scoreboard_clear();

			for( u32 i = 0; i < count; i++ )
			{
				NetworkConnectionHandle handle;
				if( !buffer.try_read<NetworkConnectionHandle>( handle ) ) { return; }

				Score score;
				if( !buffer.try_read<Score>( score ) ) { return; }

				GameState::scoreboard_player_register( handle );
				GameState::scoreboard_player_update( handle, score.kills, score.deaths, score.ping );
			}
		}
		return;

		case PacketID_TCP_PlayerDisconnect:
		{
			NetworkConnectionHandle handle;
			if( !buffer.try_read<NetworkConnectionHandle>( handle ) ) { return; }
			Players::states.remove( handle );
			Players::positions.remove( handle );
		}
		return;

		case PacketID_TCP_PlayerRespawn:
		{
			float_v3 position;
			if( !buffer.try_read<float_v3>( position ) ) { return; }

			float yaw;
			if( !buffer.try_read<float>( yaw ) ) { return; }

			if( !vector_is_finite( position ) || !value_is_finite( yaw ) ) { return; }

			// TODO: Consolidate all of these!
			PlayerState &state = Players::get_player_state( client.handle );
			state.input.position = position;
			state.health = 1.0f;
			state.alive = true;
			playerController.position = position;
			camera.position = position;
			camera.yaw = yaw;
			camera.pitch = 0.0f;
		}
		return;

		case PacketID_TCP_PlayerDamage:
		{
			NetworkConnectionHandle enemy;
			if( !buffer.try_read<NetworkConnectionHandle>( enemy ) ) { return; }

			float_v3 direction;
			if( !buffer.try_read<float_v3>( direction ) ) { return; }
			if( !vector_is_finite( direction ) ) { return; }

			AudioEffects effects;
			effects.set_gain( 0.5f );
			effects.set_spatial_x( direction.x );
			effects.set_spatial_y( direction.y );
			effects.set_spatial_z( direction.z );
			effects.set_pitch( random.next_float( 0.95f, 1.05f ) );
			const Sound sound = random.choose( { Sound::gunshot_player_hit0, Sound::gunshot_player_hit1, Sound::gunshot_player_hit2 } );
			Audio::stereo.play_sound( sound, effects );
		}
		return;

		case PacketID_TCP_PlayerKilled:
		{
			NetworkConnectionHandle enemy;
			if( !buffer.try_read<NetworkConnectionHandle>( enemy ) ) { return; }

			AudioEffects effects;
			effects.set_gain( 0.5f );
			effects.set_pitch( random.next_float( 0.95f, 1.05f ) );
			Audio::world.play_sound( Sound::kill_normal, effects );
		}
		return;

		case PacketID_TCP_PlayerKillConfirmation:
		{
			NetworkConnectionHandle handle;
			if( !buffer.try_read<NetworkConnectionHandle>( handle ) ) { return; }

			PlayerHitType hitType;
			if( !buffer.try_read<PlayerHitType>( hitType ) ) { return; }

			Audio::ui.play_sound( Sound::kill_normal );
			if( hitType == PlayerHitType_Head ) { Audio::ui.play_sound( Sound::kill_headshot ); }
			Weapons::hitmarker_show( 1.5f, 4.0, c_red );
		}
		return;
	}
}


static void client_handle_receive_udp( MultiplayerClient &client, PacketID_UDP packetID, Buffer &buffer )
{
	switch( packetID )
	{
		default: return;

		case PacketID_UDP_PlayerState:
		{
			u32 count;
			if( !buffer.try_read<u32>( count ) ) { return; }

			for( u32 i = 0; i < count; i++ )
			{
					NetworkConnectionHandle playerHandle;
				if( !buffer.try_read<NetworkConnectionHandle>( playerHandle ) ) { return; }

					PlayerState state;
				if( !buffer.try_read<PlayerState>( state ) ) { return; }

				Players::states.set( playerHandle, state );
				if( !Players::positions.contains( playerHandle ) )
				{
					Players::positions.set( playerHandle, state.input.position );
				}
			}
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

			Weapons::fire_weapon_remote( position, direction, weaponType );
		}
		return;
	}

}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Client::init()
{
	Assert( Multiplayer::state == MultiplayerState_Null );

	Multiplayer::usernames.clear();
	Multiplayer::client.callbackOnDisconnect = client_handle_disconnect;
	Multiplayer::client.callbackOnReceiveTCP = client_handle_receive_tcp;
	Multiplayer::client.callbackOnReceiveUDP = client_handle_receive_udp;
	Multiplayer::client.init( Multiplayer::hostIP, Multiplayer::hostPort );

	if( !Multiplayer::client.connect() )
	{
		Multiplayer::client.free();
		Multiplayer::state = MultiplayerState_Null;
		return false;
	}

	random.seed( Time::seed() );

	Multiplayer::state = MultiplayerState_Client;
	return true;
}


bool Client::free()
{
	Assert( Multiplayer::state == MultiplayerState_Client );

	Multiplayer::client.disconnect();
	Multiplayer::client.free();

	Multiplayer::state = MultiplayerState_Null;
	return true;
}


void Client::update( Delta delta )
{
	ASSERT_CLIENT_STATE();

	if( positionTicker.tick( 1000.0 / 30.0 ) )
	{
		PlayerInput input;
		input.position = camera.position;
		input.vectorForward = double_v3 { camera.forward.x, camera.forward.y, camera.forward.z };
		input.yaw = camera.yaw;
		input.pitch = camera.pitch;

		Multiplayer::client.sendBuffer.clear();
		Multiplayer::client.sendBuffer.write<PlayerInput>( input );
		Multiplayer::client.udp_send( PacketID_UDP_PlayerInput, Multiplayer::client.sendBuffer );
	}

	Multiplayer::client.update( delta );
	if( !Multiplayer::is_client() ) { return; }

	Weapons::update( delta );
	GameState::update_client( delta );
}


void Client::update_debug( const Delta delta )
{
	ASSERT_CLIENT_STATE();
	// ...
}


void Client::draw( const Delta delta )
{
	ASSERT_CLIENT_STATE();
	// ...
}


void Client::draw_debug( const Delta delta )
{
	ASSERT_CLIENT_STATE();
	// ...
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Client::send_packet_chat( const char *message )
{
	ASSERT_CLIENT_STATE();
	ASSERT_CLIENT_HANDLE();
	Buffer &buffer = Multiplayer::client.sendBuffer;
	buffer.clear();
	buffer.write( message, CHATBOX_MESSAGE_LENGTH );
	buffer.write<float>( static_cast<float>( Multiplayer::client.timeConnected.s() ) );
	Multiplayer::client.tcp_send( PacketID_TCP_Chat, buffer );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////