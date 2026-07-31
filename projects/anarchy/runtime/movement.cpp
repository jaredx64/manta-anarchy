#include <movement.hpp>

#include <collisions.hpp>
#include <level.hpp>
#include <render.hpp>
#include <camera.hpp>
#include <spawnpoints.hpp>
#include <player.hpp>

#include <core/math.hpp>

#include <manta/input.hpp>
#include <manta/console.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COMPILE_NOCLIP ( 1 )
bool NOCLIP = false;
CommandHandle CMD_NOCLIP;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static double_v3 cameraPositionTo;

static float_v3 move_with_collision( const float_v3 &aabbMin, const float_v3 &aabbMax,
	const float_v3 &startPos, const float_v3 &delta,
	Collisions &collisions, float_v3 *outGroundNormal = nullptr, int maxIterations = 4 )
{
	const float DIST_EPSILON = 0.1f;
	const float MIN_REMAIN = 1e-5f;

	float_v3 pos = startPos;
	float_v3 velocity = delta;

	bool foundGround = false;
	float_v3 groundNormal = float_v3 { 0.0f, 0.0f, 1.0f };

	float allFraction = 0.0f;

	for( int iteration = 0; iteration < maxIterations; ++iteration )
	{
		const float velLenSqr = velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z;
		if( velLenSqr < MIN_REMAIN * MIN_REMAIN ) { break; }

		AABBSweepHitFloat hit;
		if( !collisions.aabb_sweep( aabbMin, aabbMax, pos, velocity, hit ) )
		{
			pos.x += velocity.x;
			pos.y += velocity.y;
			pos.z += velocity.z;
			break;
		}

		float safeMove = hit.time;
		if( safeMove > 0.0001f )
		{
			float velLen = sqrtf( velLenSqr );
			float distEpsilon = DIST_EPSILON / velLen;
			safeMove = fmaxf( 0.0f, safeMove - distEpsilon );
		}

		pos.x += velocity.x * safeMove;
		pos.y += velocity.y * safeMove;
		pos.z += velocity.z * safeMove;

		allFraction += safeMove * ( 1.0f - allFraction );

		// Ground Detection
		if( hit.normal.z > 0.7f )
		{
			foundGround = true;
			groundNormal = hit.normal;
		}

		const float timeLeft = 1.0f - safeMove;
		velocity.x *= timeLeft;
		velocity.y *= timeLeft;
		velocity.z *= timeLeft;

		const float into = velocity.x * hit.normal.x + velocity.y * hit.normal.y + velocity.z * hit.normal.z;
		if( into < 0.0f )
		{
			const bool isWall = hit.normal.z < 0.7f && hit.normal.z > -0.7f;

			if( isWall )
			{
				float_v3 horizontalNormal = float_v3 { hit.normal.x, hit.normal.y, 0.0f };

				float horizNormLen = sqrtf( horizontalNormal.x * horizontalNormal.x +
					horizontalNormal.y * horizontalNormal.y);

				if( horizNormLen > 0.001f )
				{
					horizontalNormal.x /= horizNormLen;
					horizontalNormal.y /= horizNormLen;

					const float horizInto = velocity.x * horizontalNormal.x +
						velocity.y * horizontalNormal.y;

					if( horizInto < 0.0f )
					{
						velocity.x -= horizontalNormal.x * horizInto;
						velocity.y -= horizontalNormal.y * horizInto;
					}
				}
			}
			else
			{
				velocity.x -= hit.normal.x * into;
				velocity.y -= hit.normal.y * into;
				velocity.z -= hit.normal.z * into;
			}
		}

		if( allFraction >= 0.99f ) { break; }
	}

	if( outGroundNormal )
	{
		*outGroundNormal = foundGround ? groundNormal : float_v3 { 0.0f, 0.0f, 0.0f };
	}

	return pos;
}


static bool try_unstuck( const float_v3 &aabbMin, const float_v3 &aabbMax,
	float_v3 &pos, Collisions &collisions)
{
	AABBSweepHitFloat hit;
	const float_v3 zero = float_v3 { 0.0f, 0.0f, 0.0f };

	if( !collisions.aabb_sweep( aabbMin, aabbMax, pos, zero, hit ) ) { return false; }

	const float_v3 offsets[] =
	{
		float_v3 { hit.normal.x * 0.1f, hit.normal.y * 0.1f, hit.normal.z * 0.1f },
		float_v3 { 0.1f, 0.0f, 0.0f },
		float_v3 { -0.1f, 0.0f, 0.0f },
		float_v3 { 0.0f, 0.1f, 0.0f },
		float_v3 { 0.0f, -0.1f, 0.0f },
		float_v3 { 0.0f, 0.0f, 0.1f },
		float_v3 { 0.0f, 0.0f, -0.1f },
		float_v3 { 0.1f, 0.1f, 0.0f },
		float_v3 { 0.1f, -0.1f, 0.0f },
		float_v3 { -0.1f, 0.1f, 0.0f },
		float_v3 { -0.1f, -0.1f, 0.0f },
	};

	float_v3 originalPos = pos;

	for( int i = 0; i < 11; i++ )
	{
		float_v3 testPos = float_v3
		{
			originalPos.x + offsets[i].x,
			originalPos.y + offsets[i].y,
			originalPos.z + offsets[i].z
		};

		if( !collisions.aabb_sweep( aabbMin, aabbMax, testPos, zero, hit ) )
		{
			pos = testPos;
			return true;
		}
	}

	return false;
}


void PlayerController::update( Delta delta, Collisions &collisions )
{
	float_v3 positionOld = position;

	velocity.z -= GRAVITY * delta;
	velocity.x *= 0.9f;
	velocity.y *= 0.9f;

	float_v3 velocityDelta = float_v3
	{
		static_cast<float>( velocity.x * delta ),
		static_cast<float>( velocity.y * delta ),
		static_cast<float>( velocity.z * delta )
	};

	float_v3 normalGround;
	float_v3 positionNew = move_with_collision( aabbMin, aabbMax, position, velocityDelta,
		collisions, &normalGround, 5 );

	onGround = ( normalGround.z > 0.7f );
	coyoteTimer = onGround ? COYOTE_TIME : coyoteTimer - delta;
	jumpBufferTimer -= delta;
	if( onGround && velocity.z < 0.0f ) { velocity.z = 0.0f; }

	// Jump
	if( playerController.jumpBufferTimer > 0.0 &&
		playerController.coyoteTimer > 0.0 )
	{
		playerController.apply_input_vertical( 80.0f );
		playerController.jumpBufferTimer = 0.0;
		playerController.coyoteTimer = 0.0;
	}

	// Ground Proximity
	const float_r3 groundProximityRay = float_r3 { position, float_v3 { 0.0f, 0.0f, -1.0f } };
	float_r3::hit groundProximityHit;
	level.collision.raycast_partitions( groundProximityRay, groundProximityHit );
	const float stepHeight = max( STEP_HEIGHT - groundProximityHit.distance + EYE_HEIGHT, 0.0f );

	// Steps
	if( stepHeight > 0.0f )
	{
		const float_v3 velocityHorizontal = float_v3 { velocityDelta.x, velocityDelta.y, 0.0f };
		const float velocityHorizontalLength = velocityHorizontal.length();

		if( velocityHorizontalLength > 0.001f )
		{
			const float_v3 up = float_v3 { 0.0f, 0.0f, stepHeight };
			const float_v3 down = float_v3 { 0.0f, 0.0f, -( stepHeight + 1.0f ) };

			const float_v3 stepUp =
				move_with_collision( aabbMin, aabbMax, position, up, collisions );
			const float_v3 stepForward =
				move_with_collision( aabbMin, aabbMax, stepUp, velocityHorizontal, collisions );
			const float_v3 stepDown =
				move_with_collision( aabbMin, aabbMax, stepForward, down, collisions );

			const float dx0 = positionNew.x - position.x;
			const float dy0 = positionNew.y - position.y;
			const float dx1 = stepDown.x - position.x;
			const float dy1 = stepDown.y - position.y;

			const float dist0 = dx0 * dx0 + dy0 * dy0;
			const float dist1 = dx1 * dx1 + dy1 * dy1;

			if( dist1 > dist0 + 0.01f )
			{
				positionNew = stepDown;
				interpolateZ = true;
			}
		}
	}

	// Stuck detection
	const float dx = positionNew.x - positionOld.x;
	const float dy = positionNew.y - positionOld.y;
	const float dz = positionNew.z - positionOld.z;
	const float movedDist = sqrtf( dx * dx + dy * dy + dz * dz );

	if( movedDist < 0.01f && ( fabsf( velocity.x ) > 1.0f || fabsf( velocity.y ) > 1.0f ) )
	{
		stuckFrames++;
		if( stuckFrames > 3 )
		{
			if( try_unstuck( aabbMin, aabbMax, positionNew, collisions ) )
			{
				stuckFrames = 0;
			}
		}
	}
	else
	{
		stuckFrames = 0;
	}

	position = positionNew;
}


void PlayerController::apply_input_horizontal( float_v2 directionVector, float speed )
{
	velocity.x = directionVector.x * WALK_SPEED;
	velocity.y = directionVector.y * WALK_SPEED;
}


void PlayerController::apply_input_vertical( float speed )
{
	velocity.z = JUMP_SPEED;
	onGround = false;
}


void PlayerController::try_action_jump()
{
	jumpBufferTimer = JUMP_BUFFER_TIME;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PlayerController playerController;

void movement_init()
{
	playerController.position = float_v3 { 0.0f, 0.0f, 256.0f };

#if COMPILE_NOCLIP
	CMD_NOCLIP = Console::command_init( "noclip <enable>", "Enable camera noclip mode", CONSOLE_COMMAND_LAMBDA
		{
			NOCLIP = Console::get_parameter_bool( 0, !NOCLIP );
			Console::Log( c_white, "noclip %d", NOCLIP );
		} );
#endif
}


void movement_free()
{
	Console::command_free( CMD_NOCLIP );
}


void movement_update( Delta delta )
{
	const PlayerState &state = Players::get_player_state( Multiplayer::local_handle() );

#if COMPILE_NOCLIP
	if( Keyboard::check_pressed( vk_n ) )
	{
		NOCLIP = !NOCLIP;
	}
#endif

	if( NOCLIP )
	{
		float speedForward = 0.0f;
		float speedSideways = 0.0f;
		float speedVertical = 0.0f;
		float modifier = 1.0f;

		if( Keyboard::check( vk_shift ) ) { modifier = 3.0f; }
		if( Keyboard::check( vk_control ) ) { modifier = 0.25f; }

		if( Keyboard::check( vk_w ) ) { speedForward = 100.0f; }
		if( Keyboard::check( vk_s ) ) { speedForward = -100.0f; }
		if( Keyboard::check( vk_d ) ) { speedSideways = 100.0f; }
		if( Keyboard::check( vk_a ) ) { speedSideways = -100.0f; }
		if( Keyboard::check( vk_e ) ) { speedVertical = 100.0f; }
		if( Keyboard::check( vk_q ) ) { speedVertical = -100.0f; }

		const float_v3 forward = camera.forward;
		const float_v3 sideways = float_v3 { 0.0f, 1.0f, 0.0f }.multiply( camera.matrixViewRotation );

		camera.position.x += forward.x * speedForward * modifier * delta;
		camera.position.x += sideways.x * speedSideways * modifier * delta;

		camera.position.y += forward.y * speedForward * modifier * delta;
		camera.position.y += sideways.y * speedSideways * modifier * delta;

		camera.position.z += forward.z * speedForward * modifier * delta;
		camera.position.z += sideways.z * speedSideways * modifier * delta;
		camera.position.z += speedVertical * modifier * delta;

		playerController.position = float_v3 { camera.position };
		playerController.velocity = float_v3 { 0.0f, 0.0f, 0.0f };
	}
	else
	{
		playerController.update( delta, level.collision );

		float forward = 0.0f;
		float strafe = 0.0f;
		if( Keyboard::check( vk_w ) ) { forward = 1.0f; }
		if( Keyboard::check( vk_s ) ) { forward = -1.0f; }
		if( Keyboard::check( vk_d ) ) { strafe = 1.0f; }
		if( Keyboard::check( vk_a ) ) { strafe = -1.0f; }

		const float_v2 move = float_v2
		{
			lengthdir_x( strafe, camera.yaw + 90.0f ) + lengthdir_x( forward, camera.yaw ),
			lengthdir_y( strafe, camera.yaw + 90.0f ) + lengthdir_y( forward, camera.yaw ),
		};

		if( state.alive )
		{
			if( move.length_sqr() > 0.0f )
			{
				playerController.apply_input_horizontal( move, 40.0f );
			}
			if( Keyboard::check_pressed( vk_space ) )
			{
				playerController.try_action_jump();
			}
		}

		camera.velocity.x = playerController.velocity.x;
		camera.velocity.y = playerController.velocity.y;
		camera.velocity.z = playerController.velocity.z;

		// Position
		cameraPositionTo = playerController.position;

		if( playerController.interpolateX )
		{
			camera.position.x = lerp_delta( camera.position.x, cameraPositionTo.x, 16.0, delta );
			if( fabs( camera.position.x - cameraPositionTo.x ) < 0.01 ) { playerController.interpolateX = false; }
		}
		else
		{
			camera.position.x = cameraPositionTo.x;
		}

		if( playerController.interpolateY )
		{
			camera.position.y = lerp_delta( camera.position.y, cameraPositionTo.y, 16.0, delta );
			if( fabs( camera.position.y - cameraPositionTo.y ) < 0.01 ) { playerController.interpolateY = false; }
		}
		else
		{
			camera.position.y = cameraPositionTo.y;
		}

		if( playerController.interpolateZ )
		{
			camera.position.z = lerp_delta( camera.position.z, cameraPositionTo.z, 16.0, delta );
			if( fabs( camera.position.z - cameraPositionTo.z ) < 0.01 ) { playerController.interpolateZ = false; }
		}
		else
		{
			camera.position.z = cameraPositionTo.z;
		}

		if( playerController.position.z < -128.0 )
		{
			playerController.position = float_v3 { 0.0f, 0.0f, 256.0f };
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////