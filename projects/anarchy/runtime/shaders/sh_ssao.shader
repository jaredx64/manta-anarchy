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
};

fragment_input FragmentInput
{
    float4 position position_in;
    float2 uv;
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

uniform_buffer( 1 ) UniformsSSAO
{
    float4x4 uInverseProjection;
    float2 uScreenDimension;
    float2 padding0; // unused (was frustumCorner)
    float2 nearFar;
    float uInverseAspectRatio;
};

texture2D( 0, float ) textureDepth;
texture2D( 1, float4 ) textureNormal;
texture2D( 2, float4 ) textureNoise;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void vertex_main( BuiltinVertex In, VertexOutput Out, UniformsPipeline Pipeline )
{
    Out.position = mul( Pipeline.matrixMVP, float4( In.position, 1.0 ) );
    Out.uv = In.uv;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SSAO_RADIUS   0.5
#define SSAO_SAMPLES  16
#define SSAO_POWER    2.0
#define SSAO_BIAS     0.025

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// View-space reconstruction (D3D11: depth 0→1, no Y flip)
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

float3 ReconstructViewPos(float2 uv, float depth, float4x4 invProj)
{
    float4 clip;
    clip.xy = uv * 2.0 - 1.0;   // NDC
    clip.z  = depth;            // D3D depth
    clip.w  = 1.0;

    float4 view = mul(invProj, clip);
    return view.xyz / view.w;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

float rand(float2 co)
{
    return frac(sin(dot(co.xy, float2(12.9898,78.233))) * 43758.5453);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void fragment_main(FragmentInput In,
                   FragmentOutput Out,
                   UniformsPipeline Pipeline,
                   UniformsSSAO Uniforms)
{
    float2 uv = In.uv;

    float depth = texture_sample_2d(textureDepth, uv).r;

    // Background
    if (depth >= 1.0)
    {
        Out.color = float4(1,1,1,1);
        return;
    }

    float3 viewPos = ReconstructViewPos(uv, depth, Uniforms.uInverseProjection);
    float3 normal  = normalize(texture_sample_2d(textureNormal, uv).xyz);

    ////////////////////////////////////////////////////////////////////////
    // Build TBN basis with noise rotation
    ////////////////////////////////////////////////////////////////////////

    float2 noiseScale = Uniforms.uScreenDimension / 4.0;
    float3 randomVec  = normalize(
        texture_sample_2d(textureNoise, uv * noiseScale).xyz * 2.0 - 1.0
    );

    float3 tangent   = normalize(randomVec - normal * dot(randomVec, normal));
    float3 bitangent = cross(normal, tangent);
    float3x3 TBN     = float3x3(tangent, bitangent, normal);

    ////////////////////////////////////////////////////////////////////////

    float occlusion = 0.0;

    for (int i = 0; i < SSAO_SAMPLES; ++i)
    {
        // Hemisphere sample
        float3 sampleDir = normalize(float3(
            rand(float2(i, uv.x)),
            rand(float2(i, uv.y)),
            rand(float2(i, uv.x + uv.y))
        ) * 2.0 - 1.0);

        sampleDir.z = abs(sampleDir.z);
        sampleDir   = mul(TBN, sampleDir);

        // Quadratic distribution (reduces banding)
        float scale = float(i) / SSAO_SAMPLES;
        scale = lerp(0.1, 1.0, scale * scale);

        float3 samplePos = viewPos + sampleDir * SSAO_RADIUS * scale;

        ////////////////////////////////////////////////////////////////////
        // Project samplePos to screen using FORWARD projection
        ////////////////////////////////////////////////////////////////////

        float4 clip = mul(Pipeline.matrixPerspective, float4(samplePos, 1.0));
        clip.xyz /= clip.w;

        float2 offsetUV = clip.xy * 0.5 + 0.5;

        if (offsetUV.x < 0 || offsetUV.x > 1 ||
            offsetUV.y < 0 || offsetUV.y > 1)
		{
			continue;
		}

        ////////////////////////////////////////////////////////////////////
        // Depth compare
        ////////////////////////////////////////////////////////////////////

        float sampleDepth = texture_sample_2d(textureDepth, offsetUV).r;
        float3 sampleViewPos = ReconstructViewPos(offsetUV, sampleDepth, Uniforms.uInverseProjection);

        // D3D view space: camera looks down -Z
        // More negative Z = farther away

        float rangeCheck = smoothstep(
            0.0,
            1.0,
            SSAO_RADIUS / abs(viewPos.z - sampleViewPos.z)
        );

        float occluded = (sampleViewPos.z <= samplePos.z - SSAO_BIAS) ? 1.0 : 0.0;

        occlusion += occluded * rangeCheck;
    }

    occlusion = 1.0 - (occlusion / SSAO_SAMPLES);
    occlusion = pow(saturate(occlusion), SSAO_POWER);

    Out.color = float4(occlusion, occlusion, occlusion, 1.0);
}