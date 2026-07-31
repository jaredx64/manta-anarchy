#include <shader_api.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

vertex_input VertexLine3D
{
};


vertex_output VertexOutput
{
	float4 position position_out;
	float4 color;
};

fragment_input FragmentInput
{
	float4 position position_in;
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

uniform_buffer( 1 ) UniformsLine3D
{
	float3 p1;
	float3 p2;
	float4 c1;
	float4 c2;
	float2 pixelToNDC;
	float thickness;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void vertex_main( VertexLine3D In, VertexOutput Out, UniformsPipeline Pipeline, UniformsLine3D Line )
{
	bool isEnd = ( SV_VertexID >> 1 ) != 0;
	bool isSide = ( SV_VertexID & 1 ) != 0;

	float3 worldPos = isEnd ? Line.p2 : Line.p1;

	float4 clipP1 = mul( Pipeline.matrixMVP, float4( Line.p1, 1.0 ) );
	float4 clipP2 = mul( Pipeline.matrixMVP, float4( Line.p2, 1.0 ) );

	float2 ndcP1 = clipP1.xy / clipP1.w;
	float2 ndcP2 = clipP2.xy / clipP2.w;

	float2 dir = normalize( ndcP2 - ndcP1 );

	float2 perp = float2( -dir.y, dir.x );

	float side = isSide ? 1.0 : -1.0;
	float2 offsetNDC = perp * side * Line.thickness * 0.5 * Line.pixelToNDC;

	float4 clipPos = isEnd ? clipP2 : clipP1;
	clipPos.xy += offsetNDC * clipPos.w;

	Out.position = clipPos;
	Out.color = isEnd ? Line.c2 : Line.c1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void fragment_main( FragmentInput In, FragmentOutput Out )
{
	Out.color0 = In.color;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////