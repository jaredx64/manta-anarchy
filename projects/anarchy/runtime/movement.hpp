#pragma once

#include <core/types.hpp>

#include <core/math.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern bool NOCLIP;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern void movement_init();
extern void movement_free();
extern void movement_update( Delta delta );

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PlayerController
{
public:
	void update( Delta delta, class Collisions &collisions );
	void apply_input_horizontal( float_v2 directionVector, float speed );
	void apply_input_vertical( float speed );
	void try_action_jump();

public:
	float_v3 position;
	float_v3 velocity;
	bool interpolateX = false;
	bool interpolateY = false;
	bool interpolateZ = false;
	bool onGround = false;
	int stuckFrames = 0;
	double coyoteTimer = 0.0;
	double jumpBufferTimer = 0.0;

	const float EYE_HEIGHT = 12.0f;
	const float GRAVITY = 255.0f;
	const float WALK_SPEED = 40.0f;
	const float JUMP_SPEED = 88.0f;
	const float STEP_HEIGHT = 14.0f;
	const double COYOTE_TIME = 0.10;
	const double JUMP_BUFFER_TIME = 0.10;

	const float_v3 aabbMin = { -2.0f, -2.0f, -EYE_HEIGHT };
	const float_v3 aabbMax = {  2.0f,  2.0f, 2.0f };
};

extern PlayerController playerController;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////