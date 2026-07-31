#include <utility.hpp>

#include <core/string.hpp>

#include <manta/gfx.hpp>
#include <manta/window.hpp>
#include <manta/time.hpp>
#include <manta/console.hpp>

#include <render.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int multilauncherWindowInstanceID = 0;
static int multilauncherWindowInstanceCount = 0;
static Timer multilauncherWindowInstanceTimer;

void multilauncher_init( int argc, char **argv )
{
	const char *prefix = "-instance=";
	const size_t prefixLength = strlen( prefix );

	for( int i = 0; i < argc; i++ )
	{
		if( strcontains_case_insensitive( argv[i], prefix ) )
		{
			const char *value = argv[i] + prefixLength;
			const char *slash = strchr( value, '/' );

			if( slash )
			{
				multilauncherWindowInstanceID = atoi( value ) - 1;
				multilauncherWindowInstanceCount = atoi( slash + 1 );
			}
			else
			{
				multilauncherWindowInstanceID = atoi( value ) - 1;
				multilauncherWindowInstanceCount = 0;
			}

			multilauncherWindowInstanceTimer.start();
		}
	}
}


void multilauncher_apply()
{
	constexpr int displayWidth = 2560;
	constexpr int displayHeight = 1440;


	if( multilauncherWindowInstanceTimer.running() && multilauncherWindowInstanceTimer.ms() > 16.0 )
	{
		multilauncherWindowInstanceTimer.stop();


		switch( multilauncherWindowInstanceCount )
		{
			case 0:
			case 1:
				// Do nothing
			break;

			case 2:
			{
				const int windowWidth = displayWidth / 2;
				const int windowHeight = displayHeight;

				Window::set_size( windowWidth, windowHeight );

				if( multilauncherWindowInstanceID == 0 )
				{
					Window::set_position( windowWidth * 0, 0 );
					Console::command_execute( "host" );
				}
				else if( multilauncherWindowInstanceID == 1 )
				{
					Window::set_position( windowWidth * 1, 0 );
					Console::command_execute( "connect" );
				}
			}
			break;

			case 3:
			{
				const int windowWidth = displayWidth / 2;
				const int windowHeight = displayHeight;

				Window::set_size( windowWidth, windowHeight );

				if( multilauncherWindowInstanceID == 0 )
				{
					Window::set_position( displayWidth, 0 );
					Console::command_execute( "host" );
				}
				else if( multilauncherWindowInstanceID == 1 )
				{
					Window::set_position( windowWidth * 0, 0 );
					Console::command_execute( "connect" );
				}
				else if( multilauncherWindowInstanceID == 2 )
				{
					Window::set_position( windowWidth * 1, 0 );
					Console::command_execute( "connect" );
				}
			}
			break;

			case 4:
			{
				const int windowWidth = displayWidth / 2;
				const int windowHeight = displayHeight / 2;

				Window::set_size( windowWidth, windowHeight );

				if( multilauncherWindowInstanceID == 0 )
				{
					Window::set_position( displayWidth, 0 );
					Console::command_execute( "host" );
				}
				else if( multilauncherWindowInstanceID == 1 )
				{
					Window::set_position( windowWidth * 0, 0 );
					Console::command_execute( "connect" );
				}
				else if( multilauncherWindowInstanceID == 2 )
				{
					Window::set_position( windowWidth * 1, 0 );
					Console::command_execute( "connect" );
				}
				else if( multilauncherWindowInstanceID == 3 )
				{
					Window::set_position( windowWidth / 2, windowHeight );
					Console::command_execute( "connect" );
				}
			}
			break;

			case 5:
			{
				const int windowWidth = displayWidth / 2;
				const int windowHeight = displayHeight / 2;

				Window::set_size( windowWidth, windowHeight );

				if( multilauncherWindowInstanceID == 0 )
				{
					Window::set_position( displayWidth, 0 );
					Console::command_execute( "host" );
				}
				else if( multilauncherWindowInstanceID == 1 )
				{
					Window::set_position( windowWidth * 0, windowHeight * 0 );
					Console::command_execute( "connect" );
				}
				else if( multilauncherWindowInstanceID == 2 )
				{
					Window::set_position( windowWidth * 1, windowHeight * 0 );
					Console::command_execute( "connect" );
				}
				else if( multilauncherWindowInstanceID == 3 )
				{
					Window::set_position( windowWidth * 0, windowHeight * 1 );
					Console::command_execute( "connect" );
				}
				else if( multilauncherWindowInstanceID == 4 )
				{
					Window::set_position( windowWidth * 1, windowHeight * 1 );
					Console::command_execute( "connect" );
				}
			}
			break;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void draw_line_3d( float_v3 p1, float_v3 p2, int thickness, Color c1, Color c2 )
{
	GfxRenderCommand command;
	command.shader( Shader::sh_line_3d );
	command.depth_function( GfxDepthFunction_LESS );
	Gfx::render_command_execute( command, [&]()
		{
			const float_v2 pixelToNDC = float_v2
			{
				2.0f / static_cast<float>( Gfx::viewport_width() ),
				2.0f / static_cast<float>( Gfx::viewport_height() ),
			};

			GfxUniformBuffer::UniformsLine3D.p1 = p1;
			GfxUniformBuffer::UniformsLine3D.p2 = p2;
			GfxUniformBuffer::UniformsLine3D.c1 = c1;
			GfxUniformBuffer::UniformsLine3D.c2 = c2;
			GfxUniformBuffer::UniformsLine3D.pixelToNDC = pixelToNDC;
			GfxUniformBuffer::UniformsLine3D.thickness = thickness;
			GfxUniformBuffer::UniformsLine3D.upload();

			Gfx::set_matrix_mvp( double_m44_build_identity(), camera.matrixView, camera.matrixPerspective );

			Gfx::draw_vertices( 4, GfxPrimitiveType_TriangleStrip );
		} );
}


void draw_line_3d( double_v3 p1, double_v3 p2, int thickness, Color c1, Color c2 )
{
	draw_line_3d( float_v3 { p1.x, p1.y, p1.z }, float_v3 { p2.x, p2.y, p2.z }, thickness, c1, c2 );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void draw_sphere_3d( float_v3 center, float radius, Color color, bool outline, bool depth )
{
	static StaticModel modelSphere;
	if( !modelSphere.is_initialized() ) { modelSphere.init( Model::sphere ); }

	GfxUniformBuffer::UniformsDebugPrimitive.color = color;
	GfxUniformBuffer::UniformsDebugPrimitive.upload();

	GfxRenderCommand drawCapA;
	drawCapA.shader( Shader::sh_debug_primitive );
	drawCapA.raster_cull_mode( outline ? GfxCullMode_NONE : GfxCullMode_BACK );
	drawCapA.raster_fill_mode( outline ? GfxFillMode_WIREFRAME : GfxFillMode_SOLID );
	drawCapA.depth_function( depth ? GfxDepthFunction_LESS : GfxDepthFunction_NONE );
	Gfx::render_command_execute( drawCapA, [&]()
		{
			double_m44 matrixWorld = double_m44_build_identity();
			double_m44 matrixScale = double_m44_build_scaling( radius, radius, radius );
			double_m44 matrixTranslation = double_m44_build_translation( center.x, center.y, center.z );

			matrixWorld = double_m44_multiply( matrixScale, matrixWorld );
			matrixWorld = double_m44_multiply( matrixTranslation, matrixWorld );
			Gfx::set_matrix_model( matrixWorld );

			Gfx::draw_vertex_buffer_indexed( modelSphere.vertexBuffer[0], modelSphere.indexBuffer[0] );
		} );
}


void draw_capsule_3d( float_v3 p1, float_v3 p2, float radius, Color color, bool outline, bool depth )
{
	static StaticModel modelCap;
	if( !modelCap.is_initialized() ) { modelCap.init( Model::capsule_cap ); }
	static StaticModel modelBody;
	if( !modelBody.is_initialized() ) { modelBody.init( Model::capsule_body ); }

	const float length = float_v3_distance( p1, p2 );
	if( length < 1e-6f )
	{
		draw_sphere_3d( p1, radius, color, outline, depth );
		return;
	}

	GfxUniformBuffer::UniformsDebugPrimitive.color = color;
	GfxUniformBuffer::UniformsDebugPrimitive.upload();

	double_m44 matrixRotation = double_m44_build_identity();
	const float_v3 axis = float_v3_normalize( p2 - p1 );
	float_v3 worldUp = float_v3 { 0.0f, 0.0f, 1.0f };
	if( fabsf( float_v3_dot( axis, worldUp ) ) > 0.999f )
	{
		worldUp = float_v3 { 0.0f, 1.0f, 0.0f };
	}
	const float_v3 y = float_v3_normalize( float_v3_cross( worldUp, axis ) );
	const float_v3 z = float_v3_cross( axis, y );
	const float_v3 x = axis;
	matrixRotation[0] = x.x;
	matrixRotation[1] = x.y;
	matrixRotation[2] = x.z;
	matrixRotation[4] = y.x;
	matrixRotation[5] = y.y;
	matrixRotation[6] = y.z;
	matrixRotation[8] = z.x;
	matrixRotation[9] = z.y;
	matrixRotation[0xA] = z.z;

	GfxRenderCommand drawBody;
	drawBody.shader( Shader::sh_debug_primitive );
	drawBody.raster_cull_mode( outline ? GfxCullMode_NONE : GfxCullMode_BACK );
	drawBody.raster_fill_mode( outline ? GfxFillMode_WIREFRAME : GfxFillMode_SOLID );
	drawBody.depth_function( depth ? GfxDepthFunction_LESS : GfxDepthFunction_NONE );
	Gfx::render_command_execute( drawBody, [&]()
		{
			double_m44 matrixWorld = double_m44_build_identity();
			double_m44 matrixScale = double_m44_build_scaling( length / 2, radius, radius );
			const float_v3 position = ( p1 + p2 ) * 0.5f;
			double_m44 matrixTranslation = double_m44_build_translation( position.x, position.y, position.z );

			matrixWorld = double_m44_multiply( matrixScale, matrixWorld );
			matrixWorld = double_m44_multiply( matrixRotation, matrixWorld );
			matrixWorld = double_m44_multiply( matrixTranslation, matrixWorld );
			Gfx::set_matrix_model( matrixWorld );

			Gfx::draw_vertex_buffer_indexed( modelBody.vertexBuffer[0], modelBody.indexBuffer[0] );
		} );

	GfxRenderCommand drawCapA;
	drawCapA.shader( Shader::sh_debug_primitive );
	drawCapA.raster_cull_mode( outline ? GfxCullMode_NONE : GfxCullMode_BACK );
	drawCapA.raster_fill_mode( outline ? GfxFillMode_WIREFRAME : GfxFillMode_SOLID );
	drawCapA.depth_function( depth ? GfxDepthFunction_LESS : GfxDepthFunction_NONE );
	Gfx::render_command_execute( drawCapA, [&]()
		{
			double_m44 matrixWorld = double_m44_build_identity();
			double_m44 matrixScale = double_m44_build_scaling( radius, radius, radius );
			double_m44 matrixTranslation = double_m44_build_translation( p2.x, p2.y, p2.z );

			matrixWorld = double_m44_multiply( matrixScale, matrixWorld );
			matrixWorld = double_m44_multiply( matrixRotation, matrixWorld );
			matrixWorld = double_m44_multiply( matrixTranslation, matrixWorld );
			Gfx::set_matrix_model( matrixWorld );

			Gfx::draw_vertex_buffer_indexed( modelCap.vertexBuffer[0], modelCap.indexBuffer[0] );
		} );

	GfxRenderCommand drawCapB;
	drawCapB.shader( Shader::sh_debug_primitive );
	drawCapB.raster_cull_mode( outline ? GfxCullMode_NONE : GfxCullMode_BACK );
	drawCapB.raster_fill_mode( outline ? GfxFillMode_WIREFRAME : GfxFillMode_SOLID );
	drawCapB.depth_function( depth ? GfxDepthFunction_LESS : GfxDepthFunction_NONE );
	Gfx::render_command_execute( drawCapB, [&]()
		{
			double_m44 matrixWorld = double_m44_build_identity();
			double_m44 matrixScale = double_m44_build_scaling( radius, radius, radius );
			double_m44 matrixTranslation = double_m44_build_translation( p1.x, p1.y, p1.z );

			// NOTE: This cap needs to be rotated 180 degrees
			matrixRotation[0]  = -matrixRotation[0];
			matrixRotation[1]  = -matrixRotation[1];
			matrixRotation[2]  = -matrixRotation[2];
			matrixRotation[4]  = -matrixRotation[4];
			matrixRotation[5]  = -matrixRotation[5];
			matrixRotation[6]  = -matrixRotation[6];

			matrixWorld = double_m44_multiply( matrixScale, matrixWorld );
			matrixWorld = double_m44_multiply( matrixRotation, matrixWorld );
			matrixWorld = double_m44_multiply( matrixTranslation, matrixWorld );
			Gfx::set_matrix_model( matrixWorld );

			Gfx::draw_vertex_buffer_indexed( modelCap.vertexBuffer[0], modelCap.indexBuffer[0] );
		} );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ray_intersect_sphere( const float_r3 &ray, const float_v3 &center, float radius )
{
	const float_v3 oc = ray.origin - center;
	const float b = float_v3_dot( ray.vector, oc );
	const float c = float_v3_dot( oc, oc ) - radius * radius;
	const float h = b * b - c;
	if( h < 0.0f ) { return false; }
	const float t = -b - sqrtf( h );
	return t >= 0.0f;
}


bool sphere_contains_point( const float_v3 &point, const float_v3 &center, float radius )
{
	const float_v3 d = point - center;
	return float_v3_dot( d, d ) <= radius * radius;
}


bool ray_intersect_capsule( const float_r3 &ray, const float_v3 &p1, const float_v3 &p2, float radius )
{
	const float_v3 ba = p2 - p1;
	const float_v3 oa = ray.origin - p1;
	const float baba = float_v3_dot( ba, ba );
	if( baba < 1e-8f ) { return ray_intersect_sphere( ray, p1, radius ); }

	const float bard = float_v3_dot( ba, ray.vector );
	const float baoa = float_v3_dot( ba, oa );
	const float rdoa = float_v3_dot( ray.vector, oa );
	const float oaoa = float_v3_dot( oa, oa );

	const float a = baba - bard * bard;
	const float b = baba * rdoa - baoa * bard;
	const float c = baba * oaoa - baoa * baoa - radius * radius * baba;

	const float h = b * b - a * c;
	if( h >= 0.0f && fabsf( a ) > 1e-6f )
	{
		float t = ( -b - sqrtf( h ) ) / a;
		float y = baoa + t * bard;

		if( y >= 0.0f && y <= baba && t >= 0.0f ) { return true; }

		const float_v3 oc = ( y <= 0.0f ) ? oa : ray.origin - p2;

		const float b2 = float_v3_dot( ray.vector, oc );
		const float c2 = float_v3_dot( oc, oc ) - radius * radius;
		const float h2 = b2 * b2 - c2;

		if( h2 >= 0.0f )
		{
			float t2 = -b2 - sqrtf( h2 );
			if( t2 >= 0.0f ) { return true; }
		}
	}

	return false;
}


bool capsule_contains_point( const float_v3 &point, const float_v3 &p1, const float_v3 &p2, float radius )
{
	const float_v3 ba = p2 - p1;
	const float_v3 pa = point - p1;
	const float baba = float_v3_dot( ba, ba );
	if( baba < 1e-8f ) { return sphere_contains_point( point, p1, radius ); }

	const float h = clamp( float_v3_dot( pa, ba ) / baba, 0.0f, 1.0f );

	const float_v3 d = pa - ba * h;
	return float_v3_dot( d, d ) <= radius * radius;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool value_is_finite( const double value )
{
	// Subtracting a NaN or an infinity from itself yields NaN; any finite value yields 0
	return !is_nan( value - value );
}


bool vector_is_finite( const float_v3 &vector )
{
	return value_is_finite( vector.x ) && value_is_finite( vector.y ) && value_is_finite( vector.z );
}


bool vector_is_finite( const double_v3 &vector )
{
	return value_is_finite( vector.x ) && value_is_finite( vector.y ) && value_is_finite( vector.z );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////