#include <weapons.hpp>

#include <core/math.hpp>

#include <manta/assets.hpp>
#include <manta/gfx.hpp>
#include <manta/window.hpp>
#include <manta/input.hpp>
#include <manta/3d.hpp>
#include <manta/draw.hpp>
#include <manta/random.hpp>
#include <manta/simplex.hpp>

#include <camera.hpp>
#include <render.hpp>
#include <level.hpp>
#include <particles.hpp>
#include <audio.hpp>
#include <tracers.hpp>
#include <player.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

WeaponState Weapons::state = WeaponState { };
float_v2 Weapons::reticlePositionScreen;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static Simplex s0;
static Simplex s1;
static Simplex s2;
static Random random;

static GfxVertexBuffer<GfxVertex::VertexMuzzleFlash> vertexBufferMuzzle;
static float muzzleFlashIntensity = 0.0f;
static float muzzleFlashRotation = 0.0f;
static float muzzleFlashScale = 1.0f;

static float hitmarkerAlpha = 1.0f;
static float hitmarkerScale = 1.0f;
static Color hitmarkerColor = c_white;

static Timer weaponFireTimer;

static GfxVertexBuffer<GfxVertex::VertexForward> vertexBufferWeapon[WEAPONTYPE_COUNT];
static GfxIndexBuffer indexBufferWeapon[WEAPONTYPE_COUNT];

static WeaponType weaponCurrent = WeaponType_ACR;

static bool isAiming = false;
static float aimingFactor = 0.0f;
static float_v3 weaponPosition = float_v3 { 0.0f, 0.0f, 0.0f };

static double_m44 matrixWeapon;
static double_m44 matrixWeaponView;
static double_m44 matrixWeaponProjection;

static double weaponOffsetX = 0.0;
static double weaponOffsetY = 0.0;
static double weaponOffsetZ = 0.0;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static WeaponInfo weaponInfo[WEAPONTYPE_COUNT] =
{
	/*
	// WeaponType_RPG
	{
		.model = Model::rpg,
		.textureColor = Texture::rpg,
		.positionDefault = float_v3 { -0.33f, 2.95f, -2.0f },
		.positionAiming = float_v3 { -2.0f, 0.0f, -1.48f },
		.positionMuzzle = float_v3 { 16.18f, -0.31f, 0.37f },
		.fovAiming = 0.75,
		.sensitivityAiming = 0.90,
		.soundFire = Sound::gunshot,
		.fireRateMS = 500.0f,
		.fireDamage = 1.0f,
		.hasScope = false,
	},
	*/
	// WeaponType_ACR
	{
		.model = Model::acr,
		.textureColor = Texture::acr,
		.positionDefault = float_v3 { 2.0, 2.50, -2.40 },
		.positionAiming = float_v3 { 0.90f, 0.0f, -1.48f },
		.positionMuzzle = float_v3 { 14.41f, 0.00f, 0.32f },
		.positionPivot = float_v3 { 1.82f, 0.00f, 1.50f },
		.fovAiming = 0.75,
		.sensitivityAiming = 0.70,
		.soundFire = Sound::gunshot_2,
		.fireRateMS = 125.0f,
		.fireDamage = 0.225f,
		.hasScope = false,
		.hideReticle = true,
	},
	// WeaponType_M16
	{
		.model = Model::m16,
		.textureColor = Texture::m16,
		.positionDefault = float_v3 { 0.70f, 2.90f, -2.4f },
		.positionAiming = float_v3 { -1.12f, 0.0f, -1.64f },
		.positionMuzzle = float_v3 { 16.35f, 0.00f, 0.32f },
		.positionPivot = float_v3 { 6.46f, 0.01f, 1.64f },
		.fovAiming = 0.75,
		.sensitivityAiming = 0.70,
		.soundFire = Sound::gunshot,
		.fireRateMS = 150.0f,
		.fireDamage = 0.275f,
		.hasScope = false,
		.hideReticle = true,
	},
	// WeaponType_FAMAS
	{
		.model = Model::famas,
		.textureColor = Texture::famas,
		.positionDefault = float_v3 { 0.95f, 4.0f, -3.75f },
		.positionAiming = float_v3 { -0.75f, -0.09f, -2.94f },
		.positionMuzzle = float_v3 { 19.41f, 0.00f, 0.03f },
		.positionPivot = float_v3 { 6.42f, 0.08f, 2.94f },
		.fovAiming = 0.75,
		.sensitivityAiming = 0.70,
		.soundFire = Sound::gunshot,
		.fireRateMS = 140.0f,
		.fireDamage = 0.25f,
		.hasScope = false,
		.hideReticle = true,
	},
	// WeaponType_AUG
	{
		.model = Model::aug,
		.textureColor = Texture::aug,
		.positionDefault = float_v3 { 0.30f, 3.50f, -2.75f },
		.positionAiming = float_v3 { -0.70f, 0.0f, -2.42f },
		.positionMuzzle = float_v3 { 21.08f, 0.14f, 0.23f },
		.positionPivot = float_v3 { 5.58f, 0.01f, 2.40f },
		.fovAiming = 0.50,
		.sensitivityAiming = 0.60,
		.soundFire = Sound::gunshot,
		.fireRateMS = 250.0f,
		.fireDamage = 0.35f,
		.hasScope = false,
		.hideReticle = false,
	},
	// WeaponType_AK47
	{
		.model = Model::ak47,
		.textureColor = Texture::ak47,
		.positionDefault = float_v3 { 1.25f, 2.65f, -2.40f },
		.positionAiming = float_v3 { 0.25f, 0.0f, -1.40f },
		.positionMuzzle = float_v3 { 17.12f, -0.03f, 0.19f },
		.positionPivot = float_v3 { 3.41f, 0.02f, 1.39f },
		.fovAiming = 0.75,
		.sensitivityAiming = 0.70,
		.soundFire = Sound::gunshot,
		.fireRateMS = 150.0f,
		.fireDamage = 0.225f,
		.hasScope = false,
		.hideReticle = true,
	},
	// WeaponType_HK53
	{
		.model = Model::hk53,
		.textureColor = Texture::hk53,
		.positionDefault = float_v3 { 3.93f, 2.39f, -2.50f },
		.positionAiming = float_v3 { 3.13f, 0.00f, -1.35f },
		.positionMuzzle = float_v3 { 14.41f, 0.00f, 0.32f },
		.positionPivot = float_v3 { 1.82f, 0.00f, 1.50f },
		.fovAiming = 0.80,
		.sensitivityAiming = 0.75,
		.soundFire = Sound::gunshot_2,
		.fireRateMS = 120.0f,
		.fireDamage = 0.15f,
		.hasScope = false,
		.hideReticle = true,
	},
	// WeaponType_L118
	{
		.model = Model::l118,
		.textureColor = Texture::l118,
		.positionDefault = float_v3 { 1.70f, 3.40f, -1.80f },
		.positionAiming = float_v3 { -0.65f, 0.15f, -1.45f },
		.positionMuzzle = float_v3 { 21.3f, 0.0f, -0.17f },
		.positionPivot = float_v3 { 4.28f, -0.13f, 0.71f },
		.fovAiming = 0.20,
		.sensitivityAiming = 0.15,
		.soundFire = Sound::gunshot,
		.fireRateMS = 500.0f,
		.fireDamage = 0.95f,
		.hasScope = true,
		.hideReticle = true,
	},
};


const WeaponInfo &Weapons::weapon_get_info( WeaponType weaponType )
{
	Assert( weaponType < WEAPONTYPE_COUNT );
	return weaponInfo[weaponType];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Weapons::init()
{
	// Weapon Models
	for( WeaponType type = 0; type < WEAPONTYPE_COUNT; type++ )
	{
		const Assets::ModelEntry &modelEntry = Assets::model( weaponInfo[type].model );
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[0] );

		const u32 vertexCount = meshEntry.sizeVertex / sizeof( GfxVertex::VertexForward );
		const u32 indexCount = meshEntry.sizeIndex / sizeof( u32 );

		byte *vertexData = Assets::binary_load( meshEntry.offsetVertex, meshEntry.sizeVertex );
		byte *indexData = Assets::binary_load( meshEntry.offsetIndex, meshEntry.sizeIndex );
		if( vertexData == nullptr || indexData == nullptr )
		{
			Assets::binary_free( vertexData );
			Assets::binary_free( indexData );
			ErrorReturnMsg( false, "Weapons: failed to load weapon mesh from binary" );
		}

		auto &vertexBuffer = vertexBufferWeapon[type];
		vertexBuffer.init( vertexCount, GfxWriteMode_OVERWRITE );
		vertexBuffer.write_begin();
		vertexBuffer.write( vertexData, meshEntry.sizeVertex );
		vertexBuffer.write_end();

		auto &indexBuffer = indexBufferWeapon[type];
		const double ratio = static_cast<double>( indexCount ) / static_cast<double>( vertexCount );
		indexBuffer.init( indexData, meshEntry.sizeIndex, ratio, GfxIndexBufferFormat_U32 );

		Assets::binary_free( vertexData );
		Assets::binary_free( indexData );
	}

	// Muzzle Flash Vertex Buffer
	vertexBufferMuzzle.init( 4, GfxWriteMode_OVERWRITE );
	vertexBufferMuzzle.write_begin();
	const float_v3 p0 = float_v3 { 0.0, -0.5, -0.5 };
	const float_v3 p1 = float_v3 { 0.0, -0.5, +0.5 };
	const float_v3 p2 = float_v3 { 0.0, +0.5, -0.5 };
	const float_v3 p3 = float_v3 { 0.0, +0.5, +0.5 };
	const u16_v2 uv0 = u16_v2 { 0x0000, 0x0000 };
	const u16_v2 uv1 = u16_v2 { 0xFFFF, 0x0000 };
	const u16_v2 uv2 = u16_v2 { 0x0000, 0xFFFF };
	const u16_v2 uv3 = u16_v2 { 0xFFFF, 0xFFFF };
	vertexBufferMuzzle.write( GfxVertex::VertexMuzzleFlash { p0, uv0 } );
	vertexBufferMuzzle.write( GfxVertex::VertexMuzzleFlash { p1, uv1 } );
	vertexBufferMuzzle.write( GfxVertex::VertexMuzzleFlash { p2, uv2 } );
	vertexBufferMuzzle.write( GfxVertex::VertexMuzzleFlash { p3, uv3 } );
	vertexBufferMuzzle.write_end();

	// Random
	s0.seed( 0xD0B710E8 );
	s1.seed( 0x67FB0AEB );
	s2.seed( 0x1196674D );
	random.seed( 0xE60BA9A2 );

	// Timer
	weaponFireTimer.start();

	return true;
}


bool Weapons::free()
{
	vertexBufferMuzzle.free();

	for( WeaponType type = 0; type < WEAPONTYPE_COUNT; type++ )
	{
		vertexBufferWeapon[type].free();
		indexBufferWeapon[type].free();
	}

	return true;
}


void Weapons::update( Delta delta )
{
	if( !Multiplayer::is_client() ) { return; }
	if( Multiplayer::client.connectionState != ConnectionState_Established ) { return; }
	if( !Players::get_player_state( Multiplayer::local_handle() ).alive ) { return; }

	const WeaponInfo &weapon = weaponInfo[weaponCurrent];

	// ADS
	isAiming = Mouse::check( mb_right );

	// Fire
	if( weaponFireTimer.ms() >= weapon.fireRateMS && Mouse::check( mb_left )  )
	{
		fire_weapon();
		weaponFireTimer.start();
	}

	float_v3 weaponPositionTo = isAiming ?
		weaponInfo[weaponCurrent].positionAiming : weaponInfo[weaponCurrent].positionDefault;

	weaponPosition.x = lerp_delta( weaponPosition.x, weaponPositionTo.x, 12.0f, delta );
	weaponPosition.y = lerp_delta( weaponPosition.y, weaponPositionTo.y, 12.0f, delta );
	weaponPosition.z = lerp_delta( weaponPosition.z, weaponPositionTo.z, 12.0f, delta );

	aimingFactor = lerp_delta( aimingFactor, isAiming ? 1.0f : 0.0f, 10.0f, delta );

	double fovZoomTo = isAiming ? weaponInfo[weaponCurrent].fovAiming : 1.0;
	double sensitivityTo = isAiming ? weaponInfo[weaponCurrent].sensitivityAiming : 1.0;
	camera.fovZoomFactor = lerp_delta( camera.fovZoomFactor, fovZoomTo, 12.0f, delta );
	camera.sensitivityZoomFactor = lerp_delta( camera.sensitivityZoomFactor, sensitivityTo, 12.0f, delta );

	if( Mouse::check_wheel_up() )
	{
		weaponCurrent = wrap( weaponCurrent + 1, 0, WEAPONTYPE_COUNT - 1 );
		weaponOffsetX = weaponInfo[weaponCurrent].positionPivot.x;
		weaponOffsetY = weaponInfo[weaponCurrent].positionPivot.y;
		weaponOffsetZ = weaponInfo[weaponCurrent].positionPivot.z;
		weaponFireTimer.start();
	}

	if( Mouse::check_wheel_down() )
	{
		weaponCurrent = wrap( weaponCurrent - 1, 0, WEAPONTYPE_COUNT - 1 );
		weaponOffsetX = weaponInfo[weaponCurrent].positionPivot.x;
		weaponOffsetY = weaponInfo[weaponCurrent].positionPivot.y;
		weaponOffsetZ = weaponInfo[weaponCurrent].positionPivot.z;
		weaponFireTimer.start();
	}

	muzzleFlashIntensity = lerp_delta( muzzleFlashIntensity, 0.0f, 10.0f, delta );

	// Weapon Transparency
	state.transparency = lerp_delta( state.transparency, weapon.hasScope ? 1.0f - aimingFactor : 1.0f, 10.0f, delta );

	// Hitmarker
	hitmarkerAlpha = lerp_delta( hitmarkerAlpha, 0.0f, 10.0f, delta );
}


void Weapons::draw_weapon( Delta delta )
{
	if( !Multiplayer::is_client() ) { return; }
	if( !Players::get_player_state( Multiplayer::local_handle() ).alive ) { return; }


	const double aspect = static_cast<double>( Window::width_logical() ) / Window::height_logical();
	Gfx::set_matrix_mvp_3d_perspective( camera.fov, aspect, 0.01, 256.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0 );
	matrixWeaponView = Gfx::get_matrix_view();
	matrixWeaponProjection = Gfx::get_matrix_perspective();

	static double time = 0.0;
	time += delta;

	const float multiplier = 1.0f;
	if( Keyboard::check( vk_left ) ) { weaponOffsetY -= 0.5 * delta * multiplier; }
	if( Keyboard::check( vk_right ) ) { weaponOffsetY += 0.5 * delta * multiplier; }
	if( Keyboard::check( vk_pageup ) ) { weaponOffsetX += 0.5 * delta * multiplier; }
	if( Keyboard::check( vk_pagedown ) ) { weaponOffsetX -= 0.5 * delta * multiplier; }
	if( Keyboard::check( vk_up ) ) { weaponOffsetZ += 0.5 * delta * multiplier; }
	if( Keyboard::check( vk_down ) ) { weaponOffsetZ -= 0.5 * delta * multiplier; }

#if 0
	/*
	if( !Mouse::check( mb_right ) )
	{
		weaponInfo[weaponCurrent].positionPivot.x = weaponOffsetX;
		weaponInfo[weaponCurrent].positionPivot.y = weaponOffsetY;
		weaponInfo[weaponCurrent].positionPivot.z = weaponOffsetZ;
	}
	else
	{
		weaponInfo[weaponCurrent].positionPivot.x = weaponOffsetX;
		weaponInfo[weaponCurrent].positionPivot.y = weaponOffsetY;
		weaponInfo[weaponCurrent].positionPivot.z = weaponOffsetZ;
	}
	*/

	weaponInfo[weaponCurrent].positionDefault.x = weaponOffsetX;
	weaponInfo[weaponCurrent].positionDefault.y = weaponOffsetY;
	weaponInfo[weaponCurrent].positionDefault.z = weaponOffsetZ;

	if( Keyboard::check_pressed( vk_c ) )
	{
		//weaponInfo[weaponCurrent].positionPivot.x = weaponOffsetX;
		//weaponInfo[weaponCurrent].positionPivot.y = weaponOffsetY;
		//weaponInfo[weaponCurrent].positionPivot.z = weaponOffsetZ;

		char buffer[128];
		snprintf( buffer, sizeof( buffer ), "%.2ff, %.2ff, %.2ff",
			weaponOffsetX, weaponOffsetY, weaponOffsetZ );
		Window::set_clipboard( buffer );
	}
#endif

	// Bracing (Wall Avoidance)
	{
		float_r3 ray;
		float_r3::hit hit;
		ray.origin = float_v3 { camera.position };
		ray.vector = float_v3 { camera.forward.x, camera.forward.y, camera.forward.z }.normalize();
		level.collision.raycast_partitions( ray, hit );
		state.braceYawTo = lerp( 0.0f, -70.0f,
			( 1.0f - clamp( hit.distance, 0.0f, 7.0f ) / 7.0f ) * ( 1.0 - aimingFactor ) );
		state.braceYaw = lerp_delta( state.braceYaw, state.braceYawTo, 12.0f, delta );
	}

	// Momentum Roll
	{
		const float_v2 cameraForward = float_v2 { 1.0f, 0.0 }.rotate( camera.yaw - 90.0f );
		const float_v2 velocityDirection = float_v2 { camera.velocity.x, camera.velocity.y }.normalize();
		const float velocityMagnitude = float_v2 { camera.velocity.x, camera.velocity.y }.length();
		const float swayMagnitude = clamp( velocityMagnitude / 8.0f, 0.0f, 45.0f ) *
			lerp( 1.0f, 0.2f, aimingFactor );
		state.swayRollTo = velocityMagnitude > 0.0 ?
			cameraForward.dot( velocityDirection ) * swayMagnitude : 0.0;
		state.swayRoll = lerp_delta( state.swayRoll, state.swayRollTo, 8.0f, delta );
	}

	// Swing
	{
		state.swingYaw += static_cast<float>( camera.yawDelta ) * DEG2RAD_F * 1.5f;
		state.swingPitch += static_cast<float>( camera.pitchDelta ) * DEG2RAD_F * 1.5f;
		state.swingYaw *= 0.95f;
		state.swingPitch *= 0.95f;
	}

	// Recoil
	{
		state.recoilRollOffset += state.recoilRollVelocity;
		state.recoilRollOffset *= 0.80f;
		state.recoilRollVelocity *= 0.90f;
		state.recoilRoll = state.recoilRollOffset;

		state.recoilPitchOffset += state.recoilPitchVelocity;
		state.recoilPitchOffset *= 0.80f;
		state.recoilPitchVelocity *= 0.90f;
		state.recoilPitch = state.recoilPitchOffset;

		state.recoilYawOffset += state.recoilYawVelocity;
		state.recoilYawOffset *= 0.80f;
		state.recoilYawVelocity *= 0.90f;
		state.recoilYaw = state.recoilYawOffset;

		state.recoilOffsetOffset += state.recoilOffsetVelocity;
		state.recoilOffsetOffset *= 0.80f;
		state.recoilOffsetVelocity *= 0.90f;
		state.recoilOffset = state.recoilOffsetOffset;
	}

#if 1
	const float amount = lerp( 0.5f + s0.sample_unorm_fast( 0.0f, time * 0.2f ) * 3.5f, 0.5f, aimingFactor );
	state.rollBody = state.swayRoll + state.recoilRoll + s0.sample_fast( time * 0.2, 0.0f ) * amount;
	state.pitchBody = state.recoilPitchOffset + state.swingPitch + s1.sample_fast( time * 0.2, 0.0f ) * amount;
	state.yawBody = state.braceYaw + state.swingYaw + state.recoilYaw + s2.sample_fast( time * 0.2, 0.0f ) * amount;
	state.rollPivot = 0.0;
	state.pitchPivot = state.swingPitch + ( state.recoilPitchOffset * 0.5f );
	state.yawPivot = state.swingYaw + ( state.recoilYawOffset * 0.5f );
#else
	state.roll = 0.0;
	state.pitch = 0.0;
	state.yaw = 0.0;
#endif

	// Draw Weapon
	GfxRenderCommand drawWeapon;
	drawWeapon.shader( Shader::sh_forward );
	drawWeapon.depth_function( GfxDepthFunction_LESS );
	Gfx::render_command_execute( drawWeapon, [&]()
		{
			GfxUniformBuffer::RenderGlobals.fogEnabled = false;
			GfxUniformBuffer::RenderGlobals.upload();

			double_v3 scale = double_v3 { 1.0, 1.0, 1.0 };
			double_v3 rotationBody = double_v3 { state.rollBody, state.pitchBody, state.yawBody };
			double_v3 rotationPivot = double_v3 { state.rollPivot, state.pitchPivot, state.yawPivot };
			double_v3 position = weaponPosition;
			position.x += state.recoilOffset;

			double_m44 matrixModelCache = Gfx::get_matrix_model();

			double_m44 matrixToPivot = double_m44_build_translation(
				-weaponInfo[weaponCurrent].positionPivot.x, 0.0, 0.0 );
			double_m44 matrixFromPivot = double_m44_build_translation(
				weaponInfo[weaponCurrent].positionPivot.x, 0.0, 0.0 );

			matrixWeapon = double_m44_build_identity();
			double_m44 matrixScale = double_m44_build_scaling( scale.x, scale.y, scale.z );
			matrixWeapon = double_m44_multiply( matrixScale, matrixWeapon );

			double_m44 matrixRoll = double_m44_build_rotation_x( rotationBody.x * DEG2RAD );
			double_m44 matrixPitch = double_m44_build_rotation_y( rotationBody.y * DEG2RAD );
			double_m44 matrixYaw = double_m44_build_rotation_z( rotationBody.z * DEG2RAD );
			matrixWeapon = double_m44_multiply( matrixRoll, matrixWeapon );
			matrixWeapon = double_m44_multiply( matrixPitch, matrixWeapon );
			matrixWeapon = double_m44_multiply( matrixYaw, matrixWeapon );

			matrixWeapon = double_m44_multiply( matrixToPivot, matrixWeapon );
			double_m44 matrixPivotRoll = double_m44_build_rotation_x( rotationPivot.x * DEG2RAD );
			double_m44 matrixPivotPitch = double_m44_build_rotation_y( rotationPivot.y * DEG2RAD );
			double_m44 matrixPivotYaw = double_m44_build_rotation_z( rotationPivot.z * DEG2RAD );
			matrixWeapon = double_m44_multiply( matrixPivotRoll, matrixWeapon );
			matrixWeapon = double_m44_multiply( matrixPivotPitch, matrixWeapon );
			matrixWeapon = double_m44_multiply( matrixPivotYaw, matrixWeapon );
			matrixWeapon = double_m44_multiply( matrixFromPivot, matrixWeapon );

			double_m44 matrixTranslation = double_m44_build_translation( position.x, position.y, position.z );
			matrixWeapon = double_m44_multiply( matrixTranslation, matrixWeapon );

			Gfx::set_matrix_model( matrixWeapon );
			Gfx::bind_texture( 0, weaponInfo[weaponCurrent].textureColor );
			Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_LINEAR );
			Gfx::draw_vertex_buffer_indexed( vertexBufferWeapon[weaponCurrent], indexBufferWeapon[weaponCurrent] );
			Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_NEAREST );
			Gfx::set_matrix_model( matrixModelCache );
		} );

	// Draw Muzzle Flash
	GfxRenderCommand drawMuzzleFlash;
	drawMuzzleFlash.shader( Shader::sh_muzzle_flash );
	drawMuzzleFlash.depth_function( GfxDepthFunction_LESS );
	drawMuzzleFlash.blend_mode_color( GfxBlendFactor_SRC_ALPHA, GfxBlendFactor_ONE, GfxBlendOperation_ADD );
	drawMuzzleFlash.blend_mode_alpha( GfxBlendFactor_SRC_ALPHA, GfxBlendFactor_ONE, GfxBlendOperation_ADD );
	Gfx::render_command_execute( drawMuzzleFlash, [&]()
		{
			GfxUniformBuffer::UniformsMuzzle.color = float_v4 { 1.0, 1.0, 1.0, muzzleFlashIntensity };
			GfxUniformBuffer::UniformsMuzzle.upload();

			double_m44 matrixModelCache = Gfx::get_matrix_model();

			double_v3 scaleMuzzle = double_v3 { 8.0, 8.0, 8.0 } * muzzleFlashScale;
			double_v3 rotationMuzzle = double_v3 { muzzleFlashRotation, 0.0, 0.0 };
			double_v3 positionMuzzle = weaponInfo[weaponCurrent].positionMuzzle;

			double_m44 matrixMuzzle = double_m44_build_identity();
			matrixMuzzle = double_m44_multiply(
				double_m44_build_rotation_x( rotationMuzzle.x ), matrixMuzzle );
			matrixMuzzle = double_m44_multiply(
				double_m44_build_scaling( scaleMuzzle.x, scaleMuzzle.y, scaleMuzzle.z ), matrixMuzzle );
			matrixMuzzle = double_m44_multiply(
				double_m44_build_translation( positionMuzzle.x, positionMuzzle.y, positionMuzzle.z ), matrixMuzzle );

			double_v3 scaleWeapon = double_v3 { 1.0, 1.0, 1.0 };
			double_v3 rotationWeapon = double_v3 { state.rollBody, state.pitchBody, state.yawBody };
			double_v3 positionWeapon = weaponPosition;
			positionWeapon.x += state.recoilOffset;

			double_m44 matrixWeapon = matrixMuzzle;
			double_m44 matrixScale = double_m44_build_scaling( scaleWeapon.x, scaleWeapon.y, scaleWeapon.z );
			matrixWeapon = double_m44_multiply( matrixScale, matrixWeapon );
			double_m44 matrixRoll = double_m44_build_rotation_x( rotationWeapon.x * DEG2RAD );
			double_m44 matrixPitch = double_m44_build_rotation_y( rotationWeapon.y * DEG2RAD );
			double_m44 matrixYaw = double_m44_build_rotation_z( rotationWeapon.z * DEG2RAD );
			matrixWeapon = double_m44_multiply( matrixRoll, matrixWeapon );
			matrixWeapon = double_m44_multiply( matrixPitch, matrixWeapon );
			matrixWeapon = double_m44_multiply( matrixYaw, matrixWeapon );
			double_m44 matrixTranslation = double_m44_build_translation( positionWeapon.x, positionWeapon.y, positionWeapon.z );
			matrixWeapon = double_m44_multiply( matrixTranslation, matrixWeapon );

			Gfx::set_matrix_model( matrixWeapon );
			Gfx::bind_texture( 0, Texture::particle_muzzle_flash );
			Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_LINEAR );
			Gfx::draw_vertex_buffer( vertexBufferMuzzle, GfxPrimitiveType_TriangleStrip );
			Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_NEAREST );
			Gfx::set_matrix_model( matrixModelCache );
		} );

#if 0
	// Draw Muzzle Flash
	GfxRenderCommand drawPlane;
	drawMuzzleFlash.shader( Shader::sh_muzzle_flash );
	drawMuzzleFlash.depth_function( GfxDepthFunction_LESS );
	drawMuzzleFlash.blend_mode_color( GfxBlendFactor_SRC_ALPHA, GfxBlendFactor_ONE, GfxBlendOperation_ADD );
	drawMuzzleFlash.blend_mode_alpha( GfxBlendFactor_SRC_ALPHA, GfxBlendFactor_ONE, GfxBlendOperation_ADD );
	Gfx::render_command_execute( drawMuzzleFlash, [&]()
		{
			GfxUniformBuffer::UniformsMuzzle.color = float_v4 { 1.0, 1.0, 1.0, 1.0 };
			GfxUniformBuffer::UniformsMuzzle.upload();

			double_m44 matrixModelCache = Gfx::get_matrix_model();

			double_v3 scaleMuzzle = double_v3 { 0.1, 0.1, 0.1 } * muzzleFlashScale;
			double_v3 rotationMuzzle = double_v3 { muzzleFlashRotation, 0.0, 0.0 };
			double_v3 positionPlane = double_v3 { weaponOffsetX, weaponOffsetY, weaponOffsetZ };

			double_m44 matrixMuzzle = double_m44_build_identity();
			matrixMuzzle = double_m44_multiply(
				double_m44_build_rotation_x( rotationMuzzle.x ), matrixMuzzle );
			matrixMuzzle = double_m44_multiply(
				double_m44_build_scaling( scaleMuzzle.x, scaleMuzzle.y, scaleMuzzle.z ), matrixMuzzle );
			matrixMuzzle = double_m44_multiply(
				double_m44_build_translation( positionPlane.x, positionPlane.y, positionPlane.z ), matrixMuzzle );

			double_v3 scaleWeapon = double_v3 { 1.0, 1.0, 1.0 };
			double_v3 rotationWeapon = double_v3 { state.rollBody, state.pitchBody, state.yawBody };
			double_v3 positionWeapon = weaponPosition;
			positionWeapon.x += state.recoilOffset;

			double_m44 matrixWeapon = matrixMuzzle;
			double_m44 matrixScale = double_m44_build_scaling( scaleWeapon.x, scaleWeapon.y, scaleWeapon.z );
			matrixWeapon = double_m44_multiply( matrixScale, matrixWeapon );
			double_m44 matrixRoll = double_m44_build_rotation_x( rotationWeapon.x * DEG2RAD );
			double_m44 matrixPitch = double_m44_build_rotation_y( rotationWeapon.y * DEG2RAD );
			double_m44 matrixYaw = double_m44_build_rotation_z( rotationWeapon.z * DEG2RAD );
			matrixWeapon = double_m44_multiply( matrixRoll, matrixWeapon );
			matrixWeapon = double_m44_multiply( matrixPitch, matrixWeapon );
			matrixWeapon = double_m44_multiply( matrixYaw, matrixWeapon );
			double_m44 matrixTranslation = double_m44_build_translation( positionWeapon.x, positionWeapon.y, positionWeapon.z );
			matrixWeapon = double_m44_multiply( matrixTranslation, matrixWeapon );

			Gfx::set_matrix_model( matrixWeapon );
			Gfx::bind_texture( 0, Texture::TEXTURE_DEFAULT );
			Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_LINEAR );
			Gfx::draw_vertex_buffer( vertexBufferMuzzle, GfxPrimitiveType_TriangleStrip );
			Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_NEAREST );
			Gfx::set_matrix_model( matrixModelCache );
		} );
#endif
}


float_r3 Weapons::weapon_get_barrel_ray_world()
{
	// TODO: fix this later
#if 1
	float_v4 origin = float_v4 { 0.0f, 0.0f, 0.0f, 1.0f };
	float_v4 vector = float_v4 { 1.0f, 0.0f, 0.0f, 0.0f };

	origin = float_v4_multiply( origin, matrixWeapon );
	vector = float_v4_multiply( vector, matrixWeapon );

	origin = float_v4_multiply( origin, camera.matrixViewRotation );
	vector = float_v4_multiply( vector, camera.matrixViewRotation );

	origin.x += static_cast<float>( camera.position.x );
	origin.y += static_cast<float>( camera.position.y );
	origin.z += static_cast<float>( camera.position.z );

	return float_r3 { origin.xyz(), vector.xyz() };
#else
	float_v4 origin = float_v4 { camera.x, camera.y, camera.z, 1.0 };
	float_v4 vector = float_v4 { camera.forward.x, camera.forward.y, camera.forward.z, 0.0 };
	return float_r3 { origin.xyz(), vector.xyz() };
#endif
}


float_r3 Weapons::weapon_get_ray_reticle_world()
{
	const double_v2 dimensionsScreen = double_v2 { Window::width_logical(), Window::height_logical() };
	const double_v3 pointEye = camera.position;

	const double_r3 ray = ray_screen_point_to_world_perspective( reticlePositionScreen,
		dimensionsScreen, pointEye, camera.matrixView, camera.matrixPerspective );

	const float_v3 origin = float_v3 { ray.origin.x, ray.origin.y, ray.origin.z };
	const float_v3 vector = float_v3 { ray.vector.x, ray.vector.y, ray.vector.z };

	return float_r3 { origin, vector };
}


void Weapons::draw_ui_reticle( Delta delta )
{
	if( !Multiplayer::is_client() ) { return; }
	if( !Players::get_player_state( Multiplayer::local_handle() ).alive ) { return; }

	const WeaponInfo &weapon = weaponInfo[weaponCurrent];

	const double_r3 rayBarrel = double_r3
		{
			double_v4_multiply(
				double_v4 { 0.0, 0.0, 0.0, 1.0 }, matrixWeapon ).xyz(),
			double_v4_multiply(
				double_v4 { 1.0, 0.0, 0.0, 0.0 }, matrixWeapon ).xyz(),
		};

	const double_v3 positionReticleView = double_v3
		{
			rayBarrel.origin.x + rayBarrel.vector.x * 512.0,
			rayBarrel.origin.y + rayBarrel.vector.y * 512.0,
			rayBarrel.origin.z + rayBarrel.vector.z * 512.0,
		};

	const double_v3 positionOriginView = double_v3
		{
			rayBarrel.origin.x + rayBarrel.vector.x * 8.0,
			rayBarrel.origin.y + rayBarrel.vector.y * 8.0,
			rayBarrel.origin.z + rayBarrel.vector.z * 8.0,
		};

	const double_v2 dimensions = double_v2 { Window::width_logical(), Window::height_logical() };
	const double_v2 positionReticleScreen = point_world_to_screen( positionReticleView, dimensions,
		matrixWeaponView, matrixWeaponProjection );
	const double_v2 positionOriginScreen = point_world_to_screen( positionOriginView, dimensions,
		matrixWeaponView, matrixWeaponProjection );

	reticlePositionScreen = float_v2 { positionReticleScreen.x, positionReticleScreen.y };

	const u8 alpha = weapon.hideReticle ?
		static_cast<u8>( powf( 1.0f - aimingFactor, 4.0f ) * U8_MAX ) : 255;
	draw_circle( positionReticleScreen.x, positionReticleScreen.y, 4, Color { 0, 0, 0, alpha } );
	draw_circle( positionReticleScreen.x, positionReticleScreen.y, 2, Color { 255, 255, 255, alpha } );

	//draw_text_f( fnt_iosevka, 32, 256.0f, 256.0f, c_white, "%.2f, %.2f, %.2f | %.2f",
	//	weaponOffsetX, weaponOffsetY, weaponOffsetZ, lerp( 15.0f, 1.0f, aimingFactor ) );

	draw_sprite( Sprite::ui_hitmarker, 0, positionReticleScreen.x, positionReticleScreen.y,
		hitmarkerScale, hitmarkerScale,
		color_swap_alpha( hitmarkerColor, static_cast<u8>( hitmarkerAlpha * 255.0f ) ) );

	// Sniper Scope
	if( weapon.hasScope )
	{
		const Color color = Color
		{
			0, 0, 0, static_cast<u8>( powf( aimingFactor * ( 1.0f - state.transparency ), 0.5f ) * 255.0f )
		};

		draw_sprite( Sprite::ui_scope, 0, positionReticleScreen.x, positionReticleScreen.y, 1.0f, 1.0f, color );

		const Assets::SpriteEntry &sprite = Assets::sprite( Sprite::ui_scope );

		draw_rectangle(
			0.0f,
			0.0f,
			positionReticleScreen.x - sprite.width * 0.5f + 1.0f,
			Window::height_logical(), color );

		draw_rectangle(
			positionReticleScreen.x + sprite.width * 0.5f - 1.0f,
			0.0f,
			Window::width_logical(),
			Window::height_logical(),
			color );

		draw_rectangle(
			positionReticleScreen.x - sprite.width * 0.5f,
			0.0f,
			positionReticleScreen.x + sprite.width * 0.5f,
			positionReticleScreen.y - sprite.height * 0.5f + 1.0f, color );

		draw_rectangle(
			positionReticleScreen.x - sprite.width * 0.5f,
			positionReticleScreen.y + sprite.height * 0.5f - 1.0f,
			positionReticleScreen.x + sprite.width * 0.5f,
			Window::height_logical(), color );
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Weapons::fire_weapon()
{
	if( Multiplayer::state == MultiplayerState_Server ) { return; }

	float_r3 rayGunshot = Weapons::weapon_get_ray_reticle_world();
	float_r3::hit hitGunshot;

	const float_v3 *vertices = level.collision.vertices.data;
	const usize verticesCount = level.collision.vertices.count();

	if( level.collision.raycast( rayGunshot, hitGunshot ) )
	{
		const float_v3 position = float_v3
		{
			rayGunshot.origin.x + rayGunshot.vector.x * hitGunshot.distance,
			rayGunshot.origin.y + rayGunshot.vector.y * hitGunshot.distance,
			rayGunshot.origin.z + rayGunshot.vector.z * hitGunshot.distance,
		};

		float_v3 normal = triangle_calculate_normal_3d( vertices[hitGunshot.triangleID * 3 + 0],
			vertices[hitGunshot.triangleID * 3 + 1], vertices[hitGunshot.triangleID * 3 + 2] );
		if( normal.dot( rayGunshot.vector ) > 0.0f ) { normal *= -1.0f; }

		const float_v3 reflect = float_v3_reflect( rayGunshot.vector, normal );

		for( int i = 0; i < 20; i++ )
		{
			float_v3 velocity = reflect;
			velocity.x += random.next_float( -0.5f, 0.5f );
			velocity.y += random.next_float( -0.5f, 0.5f );
			velocity.z += random.next_float( -0.5f, 0.5f );
			velocity *= 20.0f;
			const float rotation = random.next_float( 0.0f, 2 * PI_F );
			Particles::create( position, velocity, rotation );
		}
	}

	muzzleFlashIntensity = 1.0f;
	muzzleFlashScale = random.next_float( 0.9f, 1.4f );
	muzzleFlashRotation = random.next_float( 0.0f, 2 * PI_F );

	const float recoilStrength = lerp( 1.0f, 0.5f, aimingFactor );
	state.recoilRollVelocity += random.next_float( -0.5f, 0.5f ) * recoilStrength;
	state.recoilPitchVelocity += random.next_float( -1.0f, -0.5f ) * recoilStrength;
	state.recoilYawVelocity += random.next_float( -0.2f, 0.2f ) * recoilStrength;
	state.recoilOffsetVelocity += random.next_float( -0.5f, 0.0f ) * recoilStrength;

	AudioEffects effects;
	effects.set_gain( 0.15f );
	effects.set_pitch( random.next_float( 0.9f, 1.1f ) );
	Audio::world.play_sound( weaponInfo[weaponCurrent].soundFire, effects );

	// Player Hit
	const PlayerRaycastHit hitPlayer = Players::raycast_players( rayGunshot );
	if( hitPlayer.handle != NetworkConnectionHandle_Null && hitPlayer.hit.distance < hitGunshot.distance )
	{
		const PlayerState &otherState = Players::get_player_state( hitPlayer.handle );

		if( otherState.alive && Players::player_is_hostile( hitPlayer.handle ) )
		{
			AudioEffects effects;
			effects.set_gain( 1.25f );
			effects.set_pitch( random.next_float( 0.9f, 1.1f ) );
			Audio::ui.play_sound( Sound::hitmarker, effects );

			if( hitPlayer.type == PlayerHitType_Head )
			{
				effects.set_gain( 0.20f );
				Audio::ui.play_sound( Sound::gunshot_player_hit1, effects );
			}

			hitmarker_show( 1.5f, 2.0f, hitPlayer.type == PlayerHitType_Head ? c_yellow : c_white );

			const float_v3 positionShotSource = rayGunshot.origin;
			const float_v3 positionShotDestination = positionShotSource + rayGunshot.vector * hitPlayer.hit.distance;

			Buffer &sendBuffer = Multiplayer::client.sendBuffer;
			sendBuffer.clear();
			sendBuffer.write<NetworkConnectionHandle>( hitPlayer.handle );
			sendBuffer.write<float_v3>( positionShotSource );
			sendBuffer.write<float_v3>( positionShotDestination );
			sendBuffer.write<PlayerHitType>( hitPlayer.type );
			sendBuffer.write<WeaponType>( weaponCurrent );
			sendBuffer.write<float>( static_cast<float>( Multiplayer::client.timeConnected.s() ) );
			Multiplayer::client.tcp_send( PacketID_TCP_PlayerDamage, sendBuffer );
		}
	}

	Buffer &sendBuffer = Multiplayer::client.sendBuffer;
	sendBuffer.clear();
	sendBuffer.write<float_v3>( rayGunshot.origin );
	sendBuffer.write<float_v3>( rayGunshot.vector );
	sendBuffer.write<WeaponType>( weaponCurrent );
	sendBuffer.write<float>( static_cast<float>( Multiplayer::client.timeConnected.s() ) );
	Multiplayer::client.udp_send( PacketID_UDP_Gunshot, sendBuffer );
}


void Weapons::fire_weapon_remote( float_v3 position, float_v3 direction, WeaponType weaponType )
{
	AudioEffects effects;
	effects.set_gain( 0.15f );
	effects.set_pitch( random.next_float( 0.9f, 1.1f ) );
	effects.set_spatial_x( camera.position.x - position.x );
	effects.set_spatial_y( camera.position.y - position.y );
	effects.set_spatial_z( camera.position.z - position.z );
	Audio::stereo.play_sound( weaponInfo[weaponType].soundFire, effects );

	Tracers::create( position, direction );
}


void Weapons::hitmarker_show( float alpha, float scale, Color color )
{
	hitmarkerAlpha = alpha;
	hitmarkerScale = scale;
	hitmarkerColor = color;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////