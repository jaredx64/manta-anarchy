#include <shader_api.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

instance_input SnowflakeInstance
{
	float4 rand packed_as( FLOAT32 );
};

vertex_input SnowflakeVertex
{
};

vertex_output VertexOutput
{
	float4 position position_out;
	float2 uv;
	float4 color;
};

fragment_input FragmentInput
{
	float4 position position_in;
	float2 uv;
	float4 color;
};

fragment_output FragmentOutput
{
	float4 color0 target( 0, COLOR );
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uniform_buffer( 0 ) UniformsPipeline
{
	float4x4 matrixModel;
	float4x4 matrixView;
	float4x4 matrixPerspective;
	float4x4 matrixMVP;
	float4x4 matrixModelInverse;
	float4x4 matrixViewInverse;
	float4x4 matrixPerspectiveInverse;
	float4x4 matrixMVPInverse;
};

uniform_buffer( 1 ) SnowflakeUniforms
{
	float3 eye;
	float time;
	float3 volumeXYZMin;
	float fadeDistanceStart;
	float3 volumeXYZMax;
	float fadeDistanceEnd;
};

texture2D( 0, float4 ) textureColor;
texture2D( 1, float4 ) textureHeightmap;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool clip_heightmap( float3 position )
{
	float2 uv = float2( ( position.xy + 512.0 ) / 1024.0 );
	float height = texture_sample_2d_level( textureHeightmap, uv, 0 ).r * 512.0 - 12.0;
	return position.z < height;
}


void vertex_main( SnowflakeVertex In, VertexOutput Out, SnowflakeInstance Instance,
	UniformsPipeline Globals, SnowflakeUniforms Uniforms )
{
	float2 positions[4];
	positions[0] = float2( 0.0, 0.0 );
	positions[1] = float2( 0.0, 1.0 );
	positions[2] = float2( 1.0, 0.0 );
	positions[3] = float2( 1.0, 1.0 );
	float2 position = positions[SV_VertexID];

	// Random Flake Attributes
	float3 randVal = Instance.rand.xyz;
	float randW = Instance.rand.w;
	float scale = 0.25 + randW * 0.75;
	float speed = 0.2 + randVal.x * 0.8;

	// Base Position
	float3 volume = Uniforms.volumeXYZMax - Uniforms.volumeXYZMin;
	float3 start = Uniforms.volumeXYZMin + randVal * volume;
	float3 worldPos = start;
	worldPos.z = Uniforms.volumeXYZMin.z +
		frac( ( start.z - Uniforms.time * speed * 4.0 ) / volume.z ) * volume.z;

	// Clip against geometry
	if( clip_heightmap( worldPos ) ) { worldPos = float3( 0.0, 0.0, -512.0 ); }

	// Wind Sway
	float phase = randVal.y * 6.2831853; // unique phase per particle
	float swayAmpX = 3.0; // sway amplitude in world units
	float swayAmpY = 2.0;
	worldPos.x = start.x + sin( Uniforms.time * speed * 0.5 + phase ) * swayAmpX;
	worldPos.y = start.y + cos( Uniforms.time * speed * 0.6 + phase * 1.3 ) * swayAmpY;

	// View Billboard Basis
#if defined( SHADER_GLSL ) || defined( SHADER_METAL )
	float3 right = float3( Globals.matrixView[0][0], Globals.matrixView[1][0], Globals.matrixView[2][0] );
	float3 up = float3( Globals.matrixView[0][1], Globals.matrixView[1][1], Globals.matrixView[2][1] );
#else
	float3 right = float3( Globals.matrixView[0][0], Globals.matrixView[0][1], Globals.matrixView[0][2] );
	float3 up = float3( Globals.matrixView[1][0], Globals.matrixView[1][1], Globals.matrixView[1][2] );
#endif

	// Quad Rotation
	float2 corner = float2( position ) * 2.0 - 1.0;
	float angle = randVal.z * 6.2831853; // random rotation angle
	float cs = cos( angle );
	float sn = sin( angle );
	float2 rotatedCorner = float2( corner.x * cs - corner.y * sn,
		corner.x * sn + corner.y * cs );

	float size = scale * 0.667;
	float3 offset = right * ( rotatedCorner.x * size ) + up * ( rotatedCorner.y * size );

	float3 worldPosOffset = worldPos + offset;

	// Project to view/clip space
	float4 viewPos = mul( Globals.matrixView, float4( worldPosOffset, 1.0 ) );
	float4 clipPos = mul( Globals.matrixPerspective, viewPos );

	// Fade
	float fade = smoothstep( Uniforms.fadeDistanceEnd, Uniforms.fadeDistanceStart,
		length( worldPos - Uniforms.eye ) );

	Out.position = clipPos;
	Out.uv = float2( position );
	Out.color = float4( 1.0, 1.0, 1.0, fade );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void fragment_main( FragmentInput In, FragmentOutput Out )
{
	float4 tex = texture_sample_2d( textureColor, In.uv );
	if( tex.a <= 0.0 ) { discard; }
	Out.color0 = tex * In.color;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////