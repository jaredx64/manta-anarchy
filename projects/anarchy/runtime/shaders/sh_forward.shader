#include <shader_api.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

vertex_input VertexForward
{
	float3 position packed_as( FLOAT32 );
	float3 normal packed_as( FLOAT32 );
	float3 tangent packed_as( FLOAT32 );
	float2 uv packed_as( UNORM16 );
};

vertex_output VertexOutput
{
	float4 position position_out;
	float4 pos;
	float3 normal;
	float2 uv;
};

fragment_input FragmentInput
{
	float4 position position_in;
	float4 pos;
	float3 normal;
	float2 uv;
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

uniform_buffer( 1 ) RenderGlobals
{
	bool fogEnabled;
	float3 cameraPosition;
	float4 fogColor;
	float offsetZ;
};

texture2D( 0, float4 ) textureColor;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void vertex_main( VertexForward In, VertexOutput Out, UniformsPipeline Pipeline, RenderGlobals Uniforms )
{
	Out.position = mul( Pipeline.matrixMVP, float4( In.position + Uniforms.offsetZ, 1.0 ) );
	Out.pos = mul( Pipeline.matrixModel, float4( In.position + Uniforms.offsetZ, 1.0 ) );
	Out.normal = In.normal;
	Out.uv = In.uv;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

float fog_strength( float depth, float start, float end )
{
	return 1.0 - saturate( ( end - depth ) / ( end - start ) );
}

void fragment_main( FragmentInput In, FragmentOutput Out, RenderGlobals Uniforms )
{
	float4 colorTexture = texture_sample_2d( textureColor, In.uv );
	if( colorTexture.a <= 0.01 ) { discard; }

	float depth = length( In.pos.xyz - Uniforms.cameraPosition.xyz );
	float fog = fog_strength( depth, 16.0, 400.0 ) *
		( 1.0 - pow( clamp( In.pos.z / 128.0, 0.0, 1.0 ), 0.5 ) );

	float4 color = float4( Uniforms.fogColor.xyz, Uniforms.fogEnabled ? Uniforms.fogColor.w : 0.0 );

	Out.color0 = float4( lerp( colorTexture.xyz, color.xyz, fog * color.w ), colorTexture.a );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////