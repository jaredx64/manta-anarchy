#pragma once

#include <core/math.hpp>

#include <types.hpp>
#include <multiplayer.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// TODO: Temporary
#include <core/hashmap.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PLAYER_COUNT_MAX ( 32 )

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct PlayerInput
{
	double_v3 position;
	double_v3 vectorForward;
	float yaw;
	float pitch;
};


struct PlayerState
{
	PlayerInput input;
	bool alive = true;
	float health = 1.0f;
	bool spectating = false;
	PlayerTeam team = PlayerTeam_A;
	NetworkConnectionHandle lastDamageSource = NetworkConnectionHandle_Null;
	PlayerHitType lastDamageType = PlayerHitType_None;
};


class Player
{
public:
	void update( Delta delta );

public:
	NetworkConnectionHandle handle = NetworkConnectionHandle_Null;
	PlayerState state = { };
	PlayerState stateNext = { };
};


struct PlayerRaycastHit
{
	NetworkConnectionHandle handle = NetworkConnectionHandle_Null;
	PlayerHitType type = PlayerHitType_None;
	float_r3::hit hit = float_r3::hit { };
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum_type( InputFlag, u16 )
{
	InputFlag_None = 0,
	InputFlag_Move_Front = ( 1 << 0 ),
	InputFlag_Move_Back = ( 1 << 1 ),
	InputFlag_Move_Left = ( 1 << 2 ),
	InputFlag_Move_Right = ( 1 << 3 ),
	InputFlag_Action_Crouch = ( 1 << 5 ),
	InputFlag_Action_Sprint = ( 1 << 6 ),
	InputFlag_Action_Slide = ( 1 << 7 ),
	InputFlag_Action_Jump = ( 1 << 8 ),
	// ...
};


struct PlayerStateInput
{
	bool moveForward;
	bool moveBackward;
	bool moveStrafeLeft;
	bool moveStrafeRight;
	bool actionCrouch;
	bool actionSprint;
	bool actionSlide;
	bool actionJump;
};


struct PlayerStateLocal
{
	InputFlag input = InputFlag_None;
	double_v3 position;
	double_v3 velocity;
	double yaw;
	double pitch;
};


struct PlayerStateNetwork
{
	InputFlag input;
	float_v3 position;
	float yaw;
	float pitch;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Players
{
	extern HashMap<NetworkConnectionHandle, PlayerState> states;
	extern HashMap<NetworkConnectionHandle, double_v3> positions;

	extern bool init();
	extern bool free();
	extern void update( Delta delta );

	extern bool register_player( NetworkConnectionHandle handle );
	extern Player &get_player( NetworkConnectionHandle handle );
	extern PlayerState &get_player_state( NetworkConnectionHandle handle );

	extern PlayerTeam player_get_team( NetworkConnectionHandle handle );
	extern bool player_is_hostile( const PlayerState &statePlayer );
	extern bool player_is_hostile( NetworkConnectionHandle handle );
	extern bool players_are_hostile( NetworkConnectionHandle handleA, NetworkConnectionHandle handleB );

	extern void draw_player( NetworkConnectionHandle handle, Delta delta );
	extern void draw_player_username( NetworkConnectionHandle handle, Delta delta );

	extern PlayerRaycastHit raycast_players( const float_r3 &ray );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////