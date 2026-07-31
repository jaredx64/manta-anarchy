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
	float4 positionWorld;
};

fragment_input FragmentInput
{
	float4 position position_in;
	float4 positionWorld;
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

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void vertex_main( VertexForward In, VertexOutput Out, UniformsPipeline Pipeline )
{
	Out.position = mul( Pipeline.matrixMVP, float4( In.position, 1.0 ) );
	Out.positionWorld = mul( Pipeline.matrixModel, float4( In.position, 1.0 ) );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void fragment_main( FragmentInput In, FragmentOutput Out )
{
	float height = saturate( ( In.positionWorld.z + 12.0 ) / 512.0 );
	Out.color0 = float4( height, height, height, 1.0 );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////