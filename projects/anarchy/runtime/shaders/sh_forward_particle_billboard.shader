#include <shader_api.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

instance_input ParticleBillboardInstance
{
	float3 position packed_as( FLOAT32 );
	float scale packed_as( FLOAT32 );
	float rotation packed_as( FLOAT32 );
	float alpha packed_as( FLOAT32 );
};

vertex_input ParticleBillboardVertex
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

texture2D( 0, float4 ) textureAmbient;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void vertex_main( ParticleBillboardVertex In, VertexOutput Out, ParticleBillboardInstance Instance,
	UniformsPipeline Globals )
{
	float2 uv;
	uv.x = ( SV_VertexID & 1 );
	uv.y = ( SV_VertexID >> 1 );
	float2 corner = uv * 2.0 - 1.0;

#if defined( SHADER_GLSL ) || defined( SHADER_METAL )
	float3 right = float3( Globals.matrixView[0][0], Globals.matrixView[1][0], Globals.matrixView[2][0] );
	float3 up = float3( Globals.matrixView[0][1], Globals.matrixView[1][1], Globals.matrixView[2][1] );
#else
	float3 right = float3( Globals.matrixView[0][0], Globals.matrixView[0][1], Globals.matrixView[0][2] );
	float3 up = float3( Globals.matrixView[1][0], Globals.matrixView[1][1], Globals.matrixView[1][2] );
#endif

	float cs = cos( Instance.rotation );
	float sn = -sin( Instance.rotation );

	float2 cornerRotated = float2( corner.x * cs - corner.y * sn, corner.x * sn + corner.y * cs );
	float3 offset = right * ( cornerRotated.x * Instance.scale ) + up * ( cornerRotated.y * Instance.scale );
	float3 positionWorld = Instance.position + offset;

	float4 positionView = mul( Globals.matrixView, float4( positionWorld, 1.0 ) );
	float4 positionClip = mul( Globals.matrixPerspective, positionView );

	Out.position = positionClip;
	Out.uv = uv;
	Out.color = float4( 1.0, 1.0, 1.0, Instance.alpha );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void fragment_main( FragmentInput In, FragmentOutput Out )
{
	float4 color = texture_sample_2d( textureAmbient, In.uv );
	if( color.a <= 0.0 ) { discard; }
	Out.color0 = color * In.color;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////