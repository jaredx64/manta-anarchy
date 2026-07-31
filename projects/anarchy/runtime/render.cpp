#include <render.hpp>

#include <manta/window.hpp>
#include <manta/draw.hpp>
#include <manta/input.hpp>
#include <manta/3d.hpp>
#include <manta/console.hpp>
#include <manta/random.hpp>

#include <player.hpp>
#include <client.hpp>
#include <server.hpp>
#include <multiplayer.hpp>
#include <weapons.hpp>
#include <particles.hpp>
#include <utility.hpp>
#include <tracers.hpp>
#include <spawnpoints.hpp>
#include <menu.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEFERRED_GBUFFER 0

static bool DEBUG_COLLISIONS = false;
DVAR( DEBUG_COLLISIONS );
static bool DEBUG_CASCADES = false;
DVAR( DEBUG_CASCADES );

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int WINDOW_WIDTH = WINDOW_WIDTH_TARGET;
int WINDOW_HEIGHT = WINDOW_HEIGHT_TARGET;
float WINDOW_SCALE_FACTOR = 1.0f;
bool WINDOW_DIRTY = false;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Level level;
Camera camera;

static Timer respawnTimer;
static float respawnTimerDuration = 5.0f;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static GfxRenderTarget rtSnowHeightMap;

static GfxRenderTarget rtWorld;
static GfxRenderTarget rtWeapon;

#if DEFERRED_GBUFFER
static GfxRenderTarget rtDeferredColor;
static GfxRenderTarget rtDeferredNormal;
static GfxRenderTarget rtSSAO;
static GfxTexture textureSSAONoise;
#endif

static GfxRenderTarget rtShadowMaps;
static double_m44 matrixShadowMapMVP[4];
static float shadowMapCascadeSplits[5] =
{
	0.0001f,
	4096.0f * 0.0125f,
	4096.0f * 0.0625f,
	4096.0f * 0.2000f,
	4096.0f * 0.6000f,
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void shadows_set_matrices( const Camera &camera, const double_v3 &sunDirection, float near, float far )
{
	const double_m44 matrixModel = double_m44_build_identity();

	const FrustumDouble frustum = frustum_build( camera.matrixView, camera.matrixPerspective,
		static_cast<double>( near ), static_cast<double>( far ) );

	double_v3 center = double_v3 { 0.0, 0.0, 0.0 };
	for( int i = 0; i < 8; i++ ) { center += frustum.corners[i]; }
	center *= 1.0 / 8.0;

	const double_v3 target = center + sunDirection;
	const double_v3 up = double_v3 { 0.0, 0.0, 1.0 };

	const double_m44 matrixView = double_m44_build_lookat(
		center.x, center.y, center.z,
		target.x, target.y, target.z,
		up.x, up.y, up.z );

	double xMin = FLOAT_MAX;
	double xMax = -FLOAT_MAX;
	double yMin = FLOAT_MAX;
	double yMax = -FLOAT_MAX;
	double zMin = FLOAT_MAX;
	double zMax = -FLOAT_MAX;

	for( int i = 0; i < 8; i++ )
	{
		const double_v3 cornerRelative = double_v3_multiply( frustum.corners[i], matrixView );

		xMin = min( xMin, cornerRelative.x );
		xMax = max( xMax, cornerRelative.x );
		yMin = min( yMin, cornerRelative.y );
		yMax = max( yMax, cornerRelative.y );
		zMin = min( zMin, cornerRelative.z );
		zMax = max( zMax, cornerRelative.z );
	}

	zMin -= 512.0;
	zMax += 512.0;
	const double_m44 matrixProjection = double_m44_build_orthographic( xMin, xMax, yMax, yMin, zMax, zMin );

	Gfx::set_matrix_mvp( matrixModel, matrixView, matrixProjection );
}


static void shadows_compute_cascade_splits( float *splits, int count, float near, float far, float lambda )
{
	for( int i = 0; i < count; i++ )
	{
		const float p = ( i + 1 ) / static_cast<float>( count );
		const float splitLog = near * powf( far / near, p );
		const float splitLinear = near + ( far - near ) * p;
		const float split = lambda * splitLog + ( 1.0f - lambda ) * splitLinear;
		splits[i] = split;
		PrintLn( "%f", split );
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void validate_render_target( GfxRenderTarget &rt )
{
	const int widthWindow = Window::width_logical();
	const int heightWindow = Window::height_logical();

	if( rt.width != widthWindow || rt.height != heightWindow )
	{
		rt.resize( widthWindow, heightWindow );
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Render::init()
{
	const int windowWidth = Window::width_logical();
	const int windowHeight = Window::height_logical();

	GfxRenderTargetDescription rtDescriptionColorDepth;
	rtDescriptionColorDepth.colorFormat = GfxColorFormat_R8G8B8A8_FLOAT;
	rtDescriptionColorDepth.depthFormat = GfxDepthFormat_R32_FLOAT;
	rtWorld.init( windowWidth, windowHeight, rtDescriptionColorDepth );
	rtWeapon.init( windowWidth, windowHeight, rtDescriptionColorDepth );

	GfxRenderTargetDescription rtDescriptionShadowMap;
	rtDescriptionShadowMap.colorFormat = GfxColorFormat_R8G8B8A8_FLOAT;
	rtDescriptionShadowMap.depthFormat = GfxDepthFormat_R32_FLOAT;
	rtShadowMaps.init( 4096, 4096, 4, rtDescriptionShadowMap );

	GfxRenderTargetDescription rtSnowHeightMapDesc;
	rtSnowHeightMapDesc.colorFormat = GfxColorFormat_R8G8B8A8_FLOAT;
	rtSnowHeightMapDesc.depthFormat = GfxDepthFormat_R32_FLOAT;
	rtSnowHeightMap.init( 512, 512, rtSnowHeightMapDesc );

#if DEFERRED_GBUFFER
	GfxRenderTargetDescription rtDescriptionGBufferColorDepth;
	rtDescriptionGBufferColorDepth.colorFormat = GfxColorFormat_R8G8B8A8_FLOAT;
	rtDescriptionGBufferColorDepth.depthFormat = GfxDepthFormat_R32_FLOAT;
	rtDeferredColor.init( windowWidth, windowHeight, rtDescriptionGBufferColorDepth );

	GfxRenderTargetDescription rtDescriptionGBufferNormal;
	rtDescriptionGBufferNormal.colorFormat = GfxColorFormat_R8G8B8A8_FLOAT;
	rtDeferredNormal.init( windowWidth, windowHeight, rtDescriptionGBufferNormal );

	GfxRenderTargetDescription rtDescriptionGBufferSSAO;
	rtDescriptionGBufferSSAO.colorFormat = GfxColorFormat_R8G8B8A8_FLOAT;
	rtSSAO.init( windowWidth, windowHeight, rtDescriptionGBufferSSAO );

	// SSAO Noise Texture
	constexpr int noiseSize = 4;
	Color noiseData[noiseSize * noiseSize];
	Random random;
	for( int i = 0; i < noiseSize * noiseSize; i++ )
	{
		noiseData[i] = Color { static_cast<u8>( random.next_float( 1.0f ) * 255.0f ), 0, 0, 255 };
	}
	textureSSAONoise.init_2d( noiseData, noiseSize, noiseSize, GfxColorFormat_R8G8B8A8_UINT );
#endif

	spawnpoints_init();

	Console::command_init( "fov <angle>", "Change camera FOV", CONSOLE_COMMAND_LAMBDA
		{
			const float fov = Console::get_parameter_float( 0, camera.fovBase );
			camera.fovBase = fov;
			Console::Log( c_white, "FOV set to %.2f", camera.fovBase );
		} );

	Console::command_init( "sensitivity <value>", "Change mouselook sensitivity", CONSOLE_COMMAND_LAMBDA
		{
			const float sensitivity = clamp( Console::get_parameter_double( 0, camera.sensitivityBase ), 0.1, 2.0 );
			camera.sensitivityBase = sensitivity;
			Console::Log( c_white, "Sensitivity set to %.2f", camera.sensitivityBase );
		} );

	respawnTimer.stop();
	Console::command_init( "respawn_timer <value>", "Change the auto respawn timer", CONSOLE_COMMAND_LAMBDA
		{
			respawnTimerDuration = clamp( Console::get_parameter_float( 0, respawnTimerDuration ), 0.0f, 1000.0f );
			Console::Log( c_white, "Respawn timer set to %.2f seconds", respawnTimerDuration );
		} );

	return true;
}


bool Render::free()
{
	spawnpoints_free();

	Tracers::free();

	level_free();

#if DEFERRED_GBUFFER
	textureSSAONoise.free();
	rtDeferredColor.free();
	rtDeferredNormal.free();
	rtSSAO.free();
#endif
	rtShadowMaps.free();
	rtWorld.free();
	rtWeapon.free();

	return true;
}


void Render::update( Delta delta )
{
	// Window Dimensions
	WINDOW_DIRTY = WINDOW_WIDTH != static_cast<int>( Window::width_logical() ) ||
		WINDOW_HEIGHT != static_cast<int>( Window::height_logical() );
	WINDOW_WIDTH = static_cast<int>( Window::width_logical() );
	WINDOW_HEIGHT = static_cast<int>( Window::height_logical() );
	WINDOW_SCALE_FACTOR = sqrtf( WINDOW_WIDTH * WINDOW_WIDTH + WINDOW_HEIGHT * WINDOW_HEIGHT ) /
		sqrtf( WINDOW_WIDTH_TARGET * WINDOW_WIDTH_TARGET + WINDOW_HEIGHT_TARGET * WINDOW_HEIGHT_TARGET );

	// Camera
	camera.update( delta );

	// Game (TODO: Move)
	if( Menu::get_state() != MenuState_None ) { return; }
	spawnpoints_update( delta );
}


void Render::draw( Delta delta )
{
	if( Menu::get_state() != MenuState_None ) { return; }

	validate_render_target( rtWorld );
	validate_render_target( rtWeapon );
#if DEFERRED_GBUFFER
	validate_render_target( rtDeferredColor );
	validate_render_target( rtDeferredNormal );
	validate_render_target( rtSSAO );
#endif

	// TODO: Temporary
	static float angle = 0.0f;
	angle += delta * 90.0f;
	const double_v3 sunDirection = double_v3_normalize(
		double_v3 { -0.5, -0.25, -0.75 } );
	static float_v4 lightPosition[8] = { float_v4 { 0.0, 0.0, 0.0, 0.0 } };
	static Color lightColor[8] = { c_red };
	static Random random;
	static int current = 0;

	// Shadows
	for( int i = 0; i < 4; i++ )
	{
		const char *renderPassNames[4] =
		{
			"Pass - Shadows (0)",
			"Pass - Shadows (1)",
			"Pass - Shadows (2)",
			"Pass - Shadows (3)",
		};

		GfxRenderPass renderPassShadows;
		renderPassShadows.set_name( renderPassNames[i] );
		renderPassShadows.target( 0, rtShadowMaps, i );
		Gfx::render_pass_begin( renderPassShadows );
		{
			Gfx::clear_color( Color { 0, 0, 0, 255 } );
			Gfx::clear_depth();

			GfxRenderCommand drawLevel;
			drawLevel.shader( Shader::sh_forward_depth );
			drawLevel.depth_function( GfxDepthFunction_LESS );
			Gfx::render_command_execute( drawLevel, [&]()
				{
					shadows_set_matrices( camera, sunDirection,
						shadowMapCascadeSplits[i], shadowMapCascadeSplits[i + 1] );
					matrixShadowMapMVP[i] = Gfx::get_matrix_mvp();
					level.draw_level( delta );

					// Draw Players (TODO: Temporary)
					for( auto &p : Players::states ) { Players::draw_player( p.key, delta ); }
				} );
		}
		Gfx::render_pass_end( renderPassShadows );
	}

	GfxRenderPass renderPassHeightmap;
	renderPassHeightmap.set_name( "Heightmap" );
	renderPassHeightmap.target( 0, rtSnowHeightMap );
	Gfx::render_pass_begin( renderPassHeightmap );
	{
		Gfx::clear_color( Color { 0, 0, 0, 0 } );
		Gfx::clear_depth();

		GfxRenderCommand drawLevel;
		drawLevel.shader( Shader::sh_heightmap );
		drawLevel.depth_function( GfxDepthFunction_LESS );
		Gfx::render_command_execute( drawLevel, [&]()
			{
				Gfx::set_matrix_mvp_2d_orthographic( -512.0f, -512.0f, 1.0f, 0.0f,
					1024.0f, 1024.0f, 512.0f, -512.0f );
				level.draw_level( delta );
			} );
	}
	Gfx::render_pass_end( renderPassHeightmap );


#if DEFERRED_GBUFFER
	static float_m44 matrixProjectionInverseSSAO;

	GfxRenderPass renderPassGBuffer;
	renderPassGBuffer.set_name( "G-Buffer" );
	renderPassGBuffer.target( 0, rtDeferredColor );
	renderPassGBuffer.target( 1, rtDeferredNormal );
	Gfx::render_pass_begin( renderPassGBuffer );
	{
		Gfx::clear_color( Color { 0, 0, 0, 255 } );
		Gfx::clear_depth();

		GfxRenderCommand drawLevel;
		drawLevel.shader( Shader::sh_generate_gbuffer );
		drawLevel.depth_function( GfxDepthFunction_LESS );
		Gfx::render_command_execute( drawLevel, [&]()
			{
				Gfx::set_matrix_mvp( double_m44_build_identity(), camera.matrixView, camera.matrixPerspective );

				matrixProjectionInverseSSAO = float_m44_inverse( Gfx::get_matrix_perspective() );

				level.draw_level( delta );

				// Draw Players (TODO: Temporary)
				for( auto &p : Players::states ) { Players::draw_player( p.key, delta ); }
			} );
	}
	Gfx::render_pass_end( renderPassGBuffer );

	GfxRenderPass renderPassSSAO;
	renderPassSSAO.set_name( "G-Buffer" );
	renderPassSSAO.target( 0, rtSSAO );
	Gfx::render_pass_begin( renderPassSSAO );
	{
		Gfx::clear_color( c_white );

		GfxRenderCommand drawSSAO;
		drawSSAO.shader( Shader::sh_ssao );
		drawSSAO.depth_function( GfxDepthFunction_NONE );
		Gfx::render_command_execute( drawSSAO, [&]()
			{
				float_v3 frustumCornerTemp = float_v3_multiply( float_v3 { 1.0f, 1.0f, 1.0f },
					matrixProjectionInverseSSAO );
				float frustumCornerX = frustumCornerTemp.x / -frustumCornerTemp.z;
      		 	float frustumCornerY = frustumCornerTemp.y / -frustumCornerTemp.z;

				GfxUniformBuffer::UniformsSSAO.uInverseProjection = matrixProjectionInverseSSAO;
				GfxUniformBuffer::UniformsSSAO.uScreenDimension =
					float_v2 { Window::width_logical(), Window::height_logical() };
				GfxUniformBuffer::UniformsSSAO.nearFar =
					float_v2 { camera.near, camera.far };
				GfxUniformBuffer::UniformsSSAO.uInverseAspectRatio = 1.0 / camera.aspect;
				GfxUniformBuffer::UniformsSSAO.upload();

				Gfx::bind_texture( 0, rtDeferredColor.textureDepth );
				Gfx::bind_texture( 1, rtDeferredNormal.textureColor );
				Gfx::bind_texture( 2, textureSSAONoise );

				Gfx::set_matrix_mvp_2d_orthographic( 0.0f, 0.0f, 1.0f, 0.0f,
					Window::width_logical(), Window::height_logical() );

				draw_quad_uv( 0.0f, 0.0f, Window::width_logical(), Window::height_logical(),
					0x0000, 0x0000, 0xFFFF, 0xFFFF );
				Gfx::quad_batch_break();
			} );
	}
	Gfx::render_pass_end( renderPassSSAO );
#endif

	// Render
	GfxRenderPass renderPassWorld;
	renderPassWorld.set_name( "Pass - World" );
	renderPassWorld.target( 0, rtWorld );
	Gfx::render_pass_begin( renderPassWorld );
	{
		Gfx::clear_color( Color { 0, 0, 0, 255 } );
		Gfx::clear_depth();

		// Sky
		GfxRenderCommand drawSky;
		drawSky.shader( Shader::SHADER_DEFAULT );
		drawSky.depth_function( GfxDepthFunction_NONE );
		Gfx::render_command_execute( drawSky, [&]()
			{
				Gfx::set_matrix_mvp( double_m44_build_identity(), camera.matrixViewLook, camera.matrixPerspective );
				level.draw_sky( delta );
			} );

		// Level Normals
		level.draw_normals( delta );

		// Level
		GfxRenderCommand drawSceneLit;
		drawSceneLit.shader( Shader::sh_forward_light );
		drawSceneLit.depth_function( GfxDepthFunction_LESS );
		drawSceneLit.raster_cull_mode( GfxCullMode_BACK );
		Gfx::render_command_execute( drawSceneLit, [&]()
			{
				/* TEMPORARY SHADOW CODE */
				GfxUniformBuffer::UniformsShadows.directionLight = sunDirection;
				GfxUniformBuffer::UniformsShadows.debug = DEBUG_CASCADES;
				for( int i = 0; i < 4; i++ )
				{
					GfxUniformBuffer::UniformsShadows.cascadesMatrixMVP[i] = matrixShadowMapMVP[i];
				}
				GfxUniformBuffer::UniformsShadows.cascadesDistance[0] = shadowMapCascadeSplits[1];
				GfxUniformBuffer::UniformsShadows.cascadesDistance[1] = shadowMapCascadeSplits[2];
				GfxUniformBuffer::UniformsShadows.cascadesDistance[2] = shadowMapCascadeSplits[3];
				GfxUniformBuffer::UniformsShadows.upload();

				/* TEMPORARY LIGHTING CODE */
				if( Keyboard::check_pressed( vk_l ) )
				{
					lightPosition[current] = float_v4 { camera.position.x, camera.position.y, camera.position.z, 1.0 };
					lightColor[current] = u8_v4
					{
						random.next_u8( 255 ),
						random.next_u8( 255 ),
						random.next_u8( 255 ),
						255U,
					};
				}

				if( Keyboard::check_pressed( vk_k ) )
				{
					current++;
					current = current % 8;
				}

				GfxUniformBuffer::UniformsLights.positionEye = camera.position;
				for( int i = 0; i < 8; i++ )
				{
					GfxUniformBuffer::UniformsLights.lightPositions[i] = lightPosition[i];
					GfxUniformBuffer::UniformsLights.lightColor[i] = lightColor[i];
				}
				GfxUniformBuffer::UniformsLights.upload();

				Gfx::set_matrix_mvp( double_m44_build_identity(), camera.matrixView, camera.matrixPerspective );
				Gfx::bind_texture( 3, rtShadowMaps.textureDepth );
				level.draw_level( delta );

				// Draw Players (TODO: Temporary)
				for( auto &p : Players::states )
				{
					if( Multiplayer::is_client() && p.key == Multiplayer::local_handle() ) { continue; }
					Players::draw_player( p.key, delta );
				}
			} );

		if( DEBUG_COLLISIONS )
		{
			Gfx::set_matrix_mvp( double_m44_build_identity(), camera.matrixView, camera.matrixPerspective );
			level.collision.draw_debug( delta );
		}

		Tracers::update( delta );
		Tracers::draw( delta );
		Particles::draw( delta );
	}

	Multiplayer::draw_debug( delta );

	spawnpoints_draw_debug( delta );
	Gfx::render_pass_end( renderPassWorld );

	// Weapon
	if( Multiplayer::is_client() && Players::get_player_state( Multiplayer::local_handle() ).alive )
	{
		GfxRenderPass renderPassWeapon;
		renderPassWeapon.set_name( "Pass - Weapon" );
		renderPassWeapon.target( 0, rtWeapon );
		Gfx::render_pass_begin( renderPassWeapon );
		{
			Gfx::clear_color( Color { 0, 0, 0, 0 } );
			Gfx::clear_depth();

			Weapons::draw_weapon( delta );
		}
		Gfx::render_pass_end( renderPassWeapon );
	}

	// GUI
	Gfx::viewport_set_size( Window::width_logical(), Window::height_logical() );

	// Player Health / Death
	static float deathFactorTarget = 0.0f;
	static float deathFactor = 0.0f;
	static bool drawWeapon = true;
	if( Multiplayer::is_client() )
	{
		const PlayerState &state = Players::get_player_state( Multiplayer::local_handle() );
		const float health = state.alive ? state.health : 0.0f;
		deathFactorTarget = clamp( 1.0f - health, 0.0f, 1.0f );
		deathFactor = lerp_delta( deathFactor, deathFactorTarget, 10.0, delta );
		drawWeapon = state.alive ? true : false;
	}
	else
	{
		deathFactorTarget = 0.0f;
		deathFactor = 0.0f;
		drawWeapon = false;
	}

	// Render
	GfxRenderCommand compositeScene;
	compositeScene.shader( Shader::sh_color_grade );
	Gfx::render_command_execute( compositeScene, GfxWorkCapture
		{
			GfxUniformBuffer::ColorGrade.hue = 0.0f;
			GfxUniformBuffer::ColorGrade.hueMergeRatio = deathFactor * 1.25;
			GfxUniformBuffer::ColorGrade.saturation = 1.0f - deathFactor * 0.25f;
			GfxUniformBuffer::ColorGrade.brightness = 1.0f;
			GfxUniformBuffer::ColorGrade.contrast = 1.0f + deathFactor * 0.25f;
			GfxUniformBuffer::ColorGrade.upload();

			const Color colorScene = color_mix( c_white, c_red, deathFactor );
			const Color colorWeapon = color_swap_alpha( colorScene,
				static_cast<u8>( Weapons::state.transparency * 255.0f ) );

			Gfx::set_matrix_mvp_2d_orthographic( 0.0f, 0.0f, 1.0f, 0.0f,
				Window::width_logical(), Window::height_logical() );

			draw_render_target( rtWorld, 0, 0, 1.0, 1.0, colorScene );

			if( drawWeapon )
			{
				draw_render_target( rtWeapon, 0, 0, 1.0, 1.0, colorWeapon );
			}
		} );

	// Player Usernames
	for( auto &p : Players::states ) { Players::draw_player_username( p.key, delta ); }

	GfxRenderCommand compositeUI;
	compositeUI.shader( Shader::SHADER_DEFAULT );
	Gfx::render_command_execute( compositeUI, GfxWorkCapture
		{
			if( Multiplayer::is_client() && !Players::get_player_state( Multiplayer::local_handle() ).alive )
			{
				if( !respawnTimer.running() ) { respawnTimer.start(); }
				if( Keyboard::check_pressed( vk_space ) ||
					( respawnTimer.running() && respawnTimer.s() > respawnTimerDuration ) )
				{
					Buffer &sendBuffer = Multiplayer::client.sendBuffer;
					sendBuffer.clear();
					Multiplayer::client.tcp_send( PacketID_TCP_PlayerRespawn, sendBuffer );
					respawnTimer.stop();
				}
				const float timeRemaining = respawnTimerDuration - respawnTimer.s();

				const char *messageA = "You died!";
				const int_v2 dimensionsA = text_dimensions( fnt_iosevka, 96, messageA );
				const char *messageB = "Press Space to respawn!";
				const int_v2 dimensionsB = text_dimensions( fnt_iosevka, 48, messageB );
				const char *messageC = "Respawning in %.1f seconds...";
				const int_v2 dimensionsC = text_dimensions_f( fnt_iosevka, 32, messageC, timeRemaining );

				draw_text( fnt_iosevka, 96,
					Window::width_logical() / 2 - dimensionsA.x / 2,
					Window::height_logical() / 2 - dimensionsA.y / 2 - 96,
					c_white, messageA );

				draw_text( fnt_iosevka, 48,
					Window::width_logical() / 2 - dimensionsB.x / 2,
					Window::height_logical() / 2 - dimensionsB.y / 2 + 96,
					c_white, messageB );

				draw_text_f( fnt_iosevka, 32,
					Window::width_logical() / 2 - dimensionsC.x / 2,
					Window::height_logical() / 2 - dimensionsC.y / 2 + 192,
					c_ltgray, messageC, timeRemaining );
			}
		} );
}


void Render::draw_debug( Delta delta )
{

}


void Render::level_load( LevelID levelID )
{
	Assert( levelID < LEVELID_COUNT );
	level.load( levelID );
	spawnpoints_load_level( levelID );
}


void Render::level_free()
{
	level.unload();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
