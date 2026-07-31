#include <player.hpp>

#include <multiplayer.hpp>

#include <manta/gfx.hpp>
#include <manta/3d.hpp>
#include <manta/window.hpp>
#include <manta/draw.hpp>

#include <gamestate.hpp>
#include <camera.hpp>
#include <render.hpp>
#include <utility.hpp>
#include <movement.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

HashMap<NetworkConnectionHandle, PlayerState> Players::states;
HashMap<NetworkConnectionHandle, double_v3> Players::positions;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static GfxVertexBuffer<GfxVertex::VertexForward> characterBodyVertexBuffer;
static GfxIndexBuffer characterBodyIndexBuffer;
static List<float_v3> characterBodyHitboxVertices;

static GfxVertexBuffer<GfxVertex::VertexForward> characterHeadVertexBuffer;
static GfxIndexBuffer characterHeadIndexBuffer;
static List<float_v3> characterHeadHitboxVertices;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Players::init()
{
	states.init();
	positions.init();

	// Load Player Body Model (TODO: Move?)
	{
		const Assets::ModelEntry &modelEntry = Assets::model( Model::character );
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[0] );
		const usize vertexCount = meshEntry.sizeVertex / sizeof( GfxVertex::VertexForward );
		const usize indexCount = meshEntry.sizeIndex / sizeof( u32 );

		byte *vertexData = Assets::binary_load( meshEntry.offsetVertex, meshEntry.sizeVertex );
		byte *indexData = Assets::binary_load( meshEntry.offsetIndex, meshEntry.sizeIndex );
		if( vertexData == nullptr || indexData == nullptr )
		{
			Assets::binary_free( vertexData );
			Assets::binary_free( indexData );
			ErrorReturnMsg( false, "Player: failed to load character body mesh from binary" );
		}

		characterBodyVertexBuffer.init( vertexCount, GfxWriteMode_OVERWRITE );
		characterBodyVertexBuffer.write_begin();
		characterBodyVertexBuffer.write( vertexData, meshEntry.sizeVertex );
		characterBodyVertexBuffer.write_end();

		const double ratio = static_cast<double>( indexCount ) / static_cast<double>( vertexCount );
		characterBodyIndexBuffer.init( indexData, meshEntry.sizeIndex, ratio, GfxIndexBufferFormat_U32 );

		characterBodyHitboxVertices.init();
		for( usize indexIndex = 0; indexIndex < indexCount; indexIndex++ )
		{
			const u32 vertexIndex = *reinterpret_cast<u32 *>( &indexData[indexIndex * sizeof( u32 )] );
			GfxVertex::VertexForward vertex = *reinterpret_cast<GfxVertex::VertexForward *>(
				&vertexData[vertexIndex * sizeof( GfxVertex::VertexForward )] );
			characterBodyHitboxVertices.add( vertex.position );
		}

		Assets::binary_free( vertexData );
		Assets::binary_free( indexData );
	}

	// Load Player Head Model (TODO: Move?)
	{
		const Assets::ModelEntry &modelEntry = Assets::model( Model::character_head );
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[0] );
		const usize vertexCount = meshEntry.sizeVertex / sizeof( GfxVertex::VertexForward );
		const usize indexCount = meshEntry.sizeIndex / sizeof( u32 );

		byte *vertexData = Assets::binary_load( meshEntry.offsetVertex, meshEntry.sizeVertex );
		byte *indexData = Assets::binary_load( meshEntry.offsetIndex, meshEntry.sizeIndex );
		if( vertexData == nullptr || indexData == nullptr )
		{
			Assets::binary_free( vertexData );
			Assets::binary_free( indexData );
			ErrorReturnMsg( false, "Player: failed to load character head mesh from binary" );
		}

		characterHeadVertexBuffer.init( vertexCount, GfxWriteMode_OVERWRITE );
		characterHeadVertexBuffer.write_begin();
		characterHeadVertexBuffer.write( vertexData, meshEntry.sizeVertex );
		characterHeadVertexBuffer.write_end();

		const double ratio = static_cast<double>( indexCount ) / static_cast<double>( vertexCount );
		characterHeadIndexBuffer.init( indexData, meshEntry.sizeIndex, ratio, GfxIndexBufferFormat_U32 );

		characterHeadHitboxVertices.init();
		for( usize indexIndex = 0; indexIndex < indexCount; indexIndex++ )
		{
			const u32 vertexIndex = *reinterpret_cast<u32 *>( &indexData[indexIndex * sizeof( u32 )] );
			GfxVertex::VertexForward vertex = *reinterpret_cast<GfxVertex::VertexForward *>(
				&vertexData[vertexIndex * sizeof( GfxVertex::VertexForward )] );
			characterHeadHitboxVertices.add( vertex.position );
		}

		Assets::binary_free( vertexData );
		Assets::binary_free( indexData );
	}

	return true;
}


bool Players::free()
{
	states.free();
	positions.free();

	characterBodyHitboxVertices.free();
	characterBodyIndexBuffer.free();
	characterBodyVertexBuffer.free();

	characterHeadHitboxVertices.free();
	characterHeadIndexBuffer.free();
	characterHeadVertexBuffer.free();

	return true;
}


void Players::update( Delta delta )
{
	// Interpolate Positions
	for( auto &positionKV : Players::positions )
	{
		const NetworkConnectionHandle handle = positionKV.key;
		Assert( Players::states.contains( handle ) );
		const PlayerState &state = Players::states[handle];
		double_v3 &position = positionKV.value;

		constexpr double INTERPOLATE_DISTANCE = 50.0 * 50.0;
		if( double_v3_length_sqr( state.input.position - position ) > INTERPOLATE_DISTANCE )
		{
			position = state.input.position;
		}
		else
		{
			position.x = lerp_delta( position.x, state.input.position.x, 20.0, delta );
			position.y = lerp_delta( position.y, state.input.position.y, 20.0, delta );
			position.z = lerp_delta( position.z, state.input.position.z, 20.0, delta );
		}
	}

	// Movement
	movement_update( delta );
}


bool Players::register_player( NetworkConnectionHandle handle )
{
	states.set( handle, PlayerState { } );
	positions.set( handle, double_v3 { 0.0, 0.0, 0.0 } );
	return true;
}


PlayerState &Players::get_player_state( NetworkConnectionHandle handle )
{
	if( Players::states.contains( handle ) )
	{
		return Players::states.get( handle );
	}

	static PlayerState PLAYER_STATE_NULL; // safe fallback
	return PLAYER_STATE_NULL;
}


PlayerTeam Players::player_get_team( NetworkConnectionHandle handle )
{
	Assert( Players::states.contains( handle ) );
	const PlayerState &state = Players::get_player_state( handle );
	return state.team;
}


bool Players::player_is_hostile( const PlayerState &stateOther )
{
	if( !Multiplayer::is_client() ) { return stateOther.team == PlayerTeam_B; }
	if( !GameState::gamemode_has_teams() ) { return true; }
	const PlayerState &stateLocal = Players::get_player_state( Multiplayer::local_handle() );
	return stateOther.team != stateLocal.team;
}


bool Players::player_is_hostile( NetworkConnectionHandle handle )
{
	const PlayerState &stateOther = Players::get_player_state( handle );
	if( !Multiplayer::is_client() ) { return stateOther.team == PlayerTeam_B; }
	if( handle == Multiplayer::local_handle() ) { return false; }
	if( !GameState::gamemode_has_teams() ) { return true; }
	const PlayerState &stateLocal = Players::get_player_state( Multiplayer::local_handle() );
	return stateOther.team != stateLocal.team;
}


bool Players::players_are_hostile( NetworkConnectionHandle handleA, NetworkConnectionHandle handleB )
{
	if( !GameState::gamemode_has_teams() ) { return true; }
	const PlayerState &stateA = Players::get_player_state( handleA );
	const PlayerState &stateB = Players::get_player_state( handleB );
	return stateA.team != stateB.team;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Players::draw_player( NetworkConnectionHandle handle, Delta delta )
{
	Assert( Players::states.contains( handle ) );
	Assert( Players::positions.contains( handle ) );
	const PlayerState &playerState = Players::states[handle];
	const PlayerInput &playerInput = playerState.input;
	const double_v3 &playerPosition = Players::positions[handle];

	if( !playerState.alive ) { return; }

	const double_v3 scale = double_v3 { 0.5, 0.5, 0.5 };
	const double_v3 rotation = double_v3 { 0.0, 0.0, playerInput.yaw };
	const double_v3 position = double_v3 { playerPosition.x, playerPosition.y, playerPosition.z - 12.0 };

	double_m44 matrixModelCache = Gfx::get_matrix_model();
	double_m44 matrixWorld = double_m44_build_identity();
	double_m44 matrixScale = double_m44_build_scaling( scale.x, scale.y, scale.z );
	matrixWorld = double_m44_multiply( matrixScale, matrixWorld );
	double_m44 matrixRotationZ = double_m44_build_rotation_z( rotation.z * DEG2RAD );
	matrixWorld = double_m44_multiply( matrixRotationZ, matrixWorld );
	double_m44 matrixTranslation = double_m44_build_translation( position.x, position.y, position.z );
	matrixWorld = double_m44_multiply( matrixTranslation, matrixWorld );

	Gfx::set_matrix_model( matrixWorld );
	Gfx::bind_texture( 0, player_is_hostile( playerState ) ? Texture::character_hostile : Texture::character_friendly );
	Gfx::draw_vertex_buffer_indexed( characterBodyVertexBuffer, characterBodyIndexBuffer );
	Gfx::set_matrix_model( matrixModelCache );
}


void Players::draw_player_username( NetworkConnectionHandle handle, Delta delta )
{
	Assert( Players::states.contains( handle ) );
	Assert( Players::positions.contains( handle ) );
	if( handle == Multiplayer::local_handle() ) { return; }
	if( !Multiplayer::usernames.contains( handle ) ) { return; }

	const PlayerState &playerState = Players::states[handle];
	if( !playerState.alive ) { return; }
	const PlayerInput &playerInput = playerState.input;
	const double_v3 &playerPosition = Players::positions[handle];
	const Multiplayer::Username &username = Multiplayer::usernames[handle];

	const float_v3 vectorToPlayer = float_v3 { playerPosition.x, playerPosition.y, playerPosition.z } - camera.position;
	const float_v3 vectorToPlayerNorm = float_v3_normalize( vectorToPlayer );
	const float_v3 vectorLookNorm = camera.forward;

	const float_v2 dimensionsScreen = float_v2
	{
		Window::width_logical(),
		Window::height_logical(),
	};

	const float cosOuter = cosf( 15.0f * DEG2RAD );
	const float cosInner = cosf( 5.0f * DEG2RAD );
	const float dotLookPlayer = float_v3_dot( vectorLookNorm, vectorToPlayerNorm );

	if( dotLookPlayer >= cosOuter )
	{
		constexpr float distanceMax = 256.0f;
		constexpr float distanceFade = 96.0f;
		const float distanceToPlayer = float_v3_length( vectorToPlayer );
		if( distanceToPlayer < distanceMax )
		{
			float_r3::hit hit;
			level.collision.raycast_partitions( float_r3 { camera.position, vectorToPlayerNorm }, hit );

			if( hit.distance > distanceToPlayer )
			{
				const float_v2 labelXY = point_world_to_screen(
					float_v3 { playerPosition.x, playerPosition.y, playerPosition.z + 2.5 },
					dimensionsScreen, camera.matrixView, camera.matrixPerspective );

				const float alphaAngle = clamp( ( dotLookPlayer - cosOuter ) / ( cosInner - cosOuter ), 0.0f, 1.0f );
				const float alphaDistance = clamp( ( distanceMax - distanceToPlayer ) / distanceFade, 0.0f, 1.0f );
				const u8 alpha = static_cast<u8>( alphaAngle * alphaDistance * 255.0f );

				const Color colorRed = Color { 255, 0, 0, alpha };
				const Color colorGreen = Color { 0, 255, 0, alpha };
				const Color colorBlack = Color { 0, 0, 0, static_cast<u8>( alpha / 2 ) };

				const int labelSize = 16;
				const int_v2 labelDimensions = text_dimensions( fnt_iosevka, labelSize, username.cstr );

				draw_text( fnt_iosevka, labelSize, labelXY.x - labelDimensions.x * 0.5f + 1,
					labelXY.y - labelDimensions.y + 1, colorBlack, username.cstr );
				draw_text( fnt_iosevka, labelSize, labelXY.x - labelDimensions.x * 0.5f,
					labelXY.y - labelDimensions.y,
					Players::player_is_hostile( handle ) ? colorRed : colorGreen, username.cstr );
			}
		}
	}
}


PlayerRaycastHit Players::raycast_players( const float_r3 &ray )
{
	for( auto &p : Players::states )
	{
		if( Multiplayer::is_client() && p.key == Multiplayer::local_handle() ) { continue; }
		const NetworkConnectionHandle handle = p.key;
		const PlayerState &playerState = p.value;
		if( !playerState.alive ) { continue; }
		const PlayerInput &playerInput = playerState.input;
		const double_v3 &playerPosition = Players::positions[p.key];

		const double_v3 scale = double_v3 { 0.5, 0.5, 0.5 };
		const double_v3 rotation = double_v3 { 0.0, 0.0, playerInput.yaw };
		const double_v3 position = double_v3 { playerPosition.x, playerPosition.y, playerPosition.z - 12.0 };

		double_m44 matrixWorld = double_m44_build_identity();
		double_m44 matrixScale = double_m44_build_scaling( scale.x, scale.y, scale.z );
		matrixWorld = double_m44_multiply( matrixScale, matrixWorld );
		double_m44 matrixRotationZ = double_m44_build_rotation_z( rotation.z * DEG2RAD );
		matrixWorld = double_m44_multiply( matrixRotationZ, matrixWorld );
		double_m44 matrixTranslation = double_m44_build_translation( position.x, position.y, position.z );
		matrixWorld = double_m44_multiply( matrixTranslation, matrixWorld );

		float_r3::hit hit;

		// Try Head
		if( ray_intersect_triangle_list( ray, matrixWorld,
			characterHeadHitboxVertices.data, characterHeadHitboxVertices.count(), hit ) )
		{
			return PlayerRaycastHit { p.key, PlayerHitType_Head, hit };
		}

		// Try Body
		if( ray_intersect_triangle_list( ray, matrixWorld,
			characterBodyHitboxVertices.data, characterBodyHitboxVertices.count(), hit ) )
		{
			return PlayerRaycastHit { p.key, PlayerHitType_Body, hit };
		}
	}

	return PlayerRaycastHit { };
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////