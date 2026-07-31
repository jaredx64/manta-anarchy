#include <shader_api.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

vertex_input VertexPosition
{
	float3 position packed_as( FLOAT32 );
};


vertex_output VertexOutput
{
	float4 position position_out;
};

fragment_input FragmentInput
{
	float4 position position_in;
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

uniform_buffer( 1 ) UniformPartition
{
	float4 color;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void vertex_main( VertexPosition In, VertexOutput Out, UniformsPipeline Pipeline )
{
	Out.position = mul( Pipeline.matrixMVP, float4( In.position, 1.0 ) );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void fragment_main( FragmentInput In, FragmentOutput Out, UniformPartition Uniforms )
{
	Out.color0 = Uniforms.color;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////