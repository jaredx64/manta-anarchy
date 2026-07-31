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
	float3 normal;
	float3 tangent;
	float2 uv;

	float3 viewPosition;
	float3 viewNormal;
	float3x3 matrixTBN;
};

fragment_input FragmentInput
{
	float4 position position_in;
	float4 positionWorld;
	float3 normal;
	float3 tangent;
	float2 uv;

	float3 viewPosition;
	float3 viewNormal;
	float3x3 matrixTBN;
};

fragment_output FragmentOutput
{
	float4 color target( 0, COLOR );
	float4 normal target( 1, COLOR );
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

texture2D( 0, float4 ) textureColor;
texture2D( 1, float4 ) textureNormal;
texture2D( 2, float4 ) textureSpecular;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void vertex_main( VertexForward In, VertexOutput Out, UniformsPipeline Pipeline )
{
	Out.position = mul( Pipeline.matrixMVP, float4( In.position, 1.0 ) );
	Out.normal = In.normal;
	Out.uv = In.uv;

	float4x4 matrixWorldView = mul( Pipeline.matrixView, Pipeline.matrixModel );
	float4 viewPosition = mul( matrixWorldView, float4( In.position, 1.0 ) );
	float4 viewNormal =  mul( matrixWorldView, float4( In.normal, 0.0 ) );
	float4 viewTangent =  mul( matrixWorldView, float4( In.tangent, 0.0 ) );

	Out.viewPosition = viewPosition.xyz;
	Out.viewNormal = viewNormal.xyz;

	float3 normal = viewNormal.xyz;
	float3 tangent = viewTangent.xyz;
	float3 bitangent = cross( normal, tangent );
#if SHADER_HLSL
	Out.matrixTBN = transpose( float3x3( tangent, bitangent, normal ) );
#else
	Out.matrixTBN = float3x3( tangent, bitangent, normal );
#endif
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void fragment_main( FragmentInput In, FragmentOutput Out )
{
	float4 matDiffuse = texture_sample_2d( textureColor, In.uv );
	if( matDiffuse.a <= 0.99 ) { discard; }
	float4 matSpecular = texture_sample_2d( textureSpecular, In.uv );
	float4 matNormal = texture_sample_2d( textureNormal, In.uv );

	float3 normal = In.viewNormal;//normalize( mul( In.matrixTBN, matNormal.xyz * 2.0 - 1.0 ) );

	Out.color = matDiffuse;
	Out.normal = float4( normal * 0.5 + 0.5, 1.0 );

	//Out.normal = float4( )
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
