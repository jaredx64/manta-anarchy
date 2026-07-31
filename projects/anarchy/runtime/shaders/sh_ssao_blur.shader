#include <shader_api.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

vertex_input BuiltinVertex
{
	float3 position packed_as( FLOAT32 );
	float2 uv packed_as( UNORM16 );
	float4 color packed_as( UNORM8 );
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
	float4 color target( 0, COLOR );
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

uniform_buffer( 1 ) UniformsSSAOBlur
{
	float2 nearFar;
	float2 uPixelCheck;
};

texture2D( 0, float4 ) textureSSAO;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void vertex_main( BuiltinVertex In, VertexOutput Out, UniformsPipeline Pipeline )
{
	Out.position = mul( Pipeline.matrixMVP, float4( In.position, 1.0 ) );
	Out.uv = In.uv;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SAMPLES 5
#define DEPTH_SENSITIVITY 700.0

void fragment_main( FragmentInput In, FragmentOutput Out, UniformsSSAOBlur Uniforms )
{
	float weights[SAMPLES];
	weights[0] = 74.0;
	weights[1] = 58.0;
	weights[2] = 32.0;
	weights[3] = 14.0;
	weights[4] = 6.0;


	float ssao = texture_sample_2d(textureSSAO, In.uv).r * weights[0];
	float totalWeight = weights[0];

	float centerDepth = texture_sample_2d(textureSSAO, In.uv).b;

	for( int i = 1; i < SAMPLES; i++ )
	{
		float2 sampleOffset = Uniforms.uPixelCheck * float(i);

		float2 sampleCoords = In.uv + sampleOffset;

		float depth = texture_sample_2d(textureSSAO, sampleCoords).b;

		float weight = max(0.0, 1.0 - abs(depth - centerDepth) * DEPTH_SENSITIVITY) * weights[i];
		ssao += texture_sample_2d(textureSSAO, sampleCoords).r * weight;
		totalWeight += weight;



		sampleCoords = In.uv - sampleOffset;

		depth = texture_sample_2d(textureSSAO, sampleCoords).b;

		weight = max(0.0, 1.0 - abs(depth - centerDepth) * DEPTH_SENSITIVITY) * weights[i];
		ssao += texture_sample_2d(textureSSAO, sampleCoords).r * weight;
		totalWeight += weight;
	}

	float ao = ssao / totalWeight;
	Out.color = float4( ao, ao, centerDepth, 1.0 ); //float4( ao, ao, centerDepth, 1.0 );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
