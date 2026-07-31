#include <minimap.hpp>

#include <manta/assets.hpp>
#include <manta/draw.hpp>

#include <level.hpp>
#include <gamestate.hpp>
#include <camera.hpp>
#include <render.hpp>
#include <player.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Texture texturesMinimap[LEVELID_COUNT] =
{
	Texture::heightmap_obscure,
	Texture::heightmap_shipment,
	Texture::heightmap_sunizona,
};

constexpr int size = 256;
constexpr int sizeHalf = size / 2;
constexpr double width = static_cast<double>( size );
constexpr double height = static_cast<double>( size );

static double zoom = 0.5;

static double_m44 matrixModelMinimap;
static double_m44 matrixRotationMinimap;
static double_m44 matrixViewMinimap;
static double_m44 matrixPerspectiveMinimap;
static double_m44 matrixMVPMinimap;

static GfxRenderTarget rtMinimap;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Minimap::init()
{
	GfxRenderTargetDescription desc;
	desc.colorFormat = GfxColorFormat_R8G8B8A8_FLOAT;
	rtMinimap.init( size, size, desc );

	return true;
}


bool Minimap::free()
{
	rtMinimap.free();

	return true;
}


void Minimap::draw( Delta delta )
{
	const double x = -camera.position.x - 512.0f;
	const double y = -camera.position.y - 512.0f;

	// Transformation Matrices
	matrixModelMinimap = double_m44_build_identity();
	matrixRotationMinimap = double_m44_build_rotation_z( ( -camera.yaw - 90.0 ) * DEG2RAD );

	matrixViewMinimap = double_m44_multiply(
		double_m44_build_translation( x, y, 0.0 ), matrixModelMinimap );
	matrixViewMinimap = double_m44_multiply(
		double_m44_build_rotation_z( ( -camera.yaw - 90.0 ) * DEG2RAD ), matrixViewMinimap );
	matrixViewMinimap = double_m44_multiply(
		double_m44_build_scaling( zoom, zoom, 1.0 ), matrixViewMinimap );
	matrixViewMinimap = double_m44_multiply(
		double_m44_build_translation( width * 0.5, height * 0.5, 0.0 ), matrixViewMinimap );
	matrixPerspectiveMinimap = double_m44_build_orthographic( 0.0, width, 0.0, height, 0.0, 1.0 );
	matrixMVPMinimap = double_m44_multiply( matrixPerspectiveMinimap,
		double_m44_multiply( matrixViewMinimap, matrixModelMinimap ) );

	GfxRenderPass passMinimap;
	passMinimap.target( 0, rtMinimap );
	Gfx::render_pass_begin( passMinimap );
	{
		Gfx::clear_color( Color { 0, 0, 20, 255 } );

		GfxRenderCommand drawMinimap;
		drawMinimap.shader( Shader::SHADER_DEFAULT );
		Gfx::render_command_execute( drawMinimap, [&]()
			{
				Gfx::set_matrix_mvp( matrixModelMinimap, matrixViewMinimap, matrixPerspectiveMinimap );
				Gfx::bind_texture( 0, texturesMinimap[GameState::levelID] );
				draw_quad_uv( 0, 0, 1024, 1024, 0, 0, 0xFFFF, 0xFFFF, Color { 225, 225, 255, 255 } );
			} );
	}
	Gfx::render_pass_end( passMinimap );

	GfxRenderCommand drawMinimap;
	drawMinimap.shader( Shader::SHADER_DEFAULT );
	Gfx::render_command_execute( drawMinimap, [&]()
		{
			Gfx::set_matrix_mvp_2d_orthographic( 0.0f, 0.0f, 1.0f, 0.0f, WINDOW_WIDTH, WINDOW_HEIGHT );

			const float scale = clamp( WINDOW_SCALE_FACTOR, 0.5f, 1.5f );
			const int size = static_cast<int>( rtMinimap.width * scale );
			const int rootX = WINDOW_WIDTH - size - 16;
			const int rootY = 16;

			draw_render_target( rtMinimap, rootX, rootY, scale, scale );

			if( Players::states.is_initialized() )
			{
				for( auto &pKV : Players::states )
				{
					//if( Players::player_is_hostile( pKV.key ) ) { continue; }
					const PlayerState &state = pKV.value;
					if( !state.alive ) { continue; }

					const float_v4 directionWorld =
						float_v4
						{
							lengthdir_x( 1.0f, pKV.value.input.yaw ),
							lengthdir_y( 1.0f, pKV.value.input.yaw ),
							0.0f,
							0.0f,
						};
					float_v4 directionMinimap = float_v4_multiply( directionWorld, matrixRotationMinimap );
					directionMinimap.normalize();

					const float_v4 positionWorld =
						float_v4
						{
							pKV.value.input.position.x + 512.0,
							pKV.value.input.position.y + 512.0,
							pKV.value.input.position.z,
							1.0,
						};
					float_v4 positionMinimap = float_v4_multiply( positionWorld, matrixMVPMinimap );
					positionMinimap.x /= positionMinimap.w;
					positionMinimap.y /= positionMinimap.w;

					positionMinimap.x = clamp( positionMinimap.x * 0.5f + 0.5f, 0.0f, 1.0f ) * size;
					positionMinimap.y = clamp( positionMinimap.y * -0.5f + 0.5f, 0.0f, 1.0f ) * size;

					draw_circle( rootX + positionMinimap.x, rootY + positionMinimap.y, 8.0f * scale,
						Players::player_is_hostile( pKV.key ) ? c_red : c_lime );

					draw_line( rootX + positionMinimap.x, rootY + positionMinimap.y,
						rootX + positionMinimap.x + directionMinimap.x * 16.0f * scale,
						rootY + positionMinimap.y + directionMinimap.y * 16.0f * scale,
						Players::player_is_hostile( pKV.key ) ? c_red : c_lime, 1.0f );
				}
			}
		} );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////