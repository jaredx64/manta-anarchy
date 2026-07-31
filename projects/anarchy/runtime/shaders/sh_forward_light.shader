#include <shader_api.hpp>

#include <shaderlib/color.h>
#include <shaderlib/vertex_formats.h>

#include "libs/sh_fog.shader"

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
	float4 positionView;
	float3 normal;
	float3 tangent;
	float2 uv;
	float3x3 matrixTBN;
};

fragment_input FragmentInput
{
	float4 position position_in;
	float4 positionWorld;
	float4 positionView;
	float3 normal;
	float3 tangent;
	float2 uv;
	float3x3 matrixTBN;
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


uniform_buffer( 1 ) UniformsShadows
{
	float3 directionLight;
	float debug;
	float4x4 cascadesMatrixMVP[4];
	float cascadesDistance[3];
};


uniform_buffer( 2 ) UniformsLights
{
	float3 positionEye;
	float4 lightPositions[8];
	float4 lightColor[8]; // rgb - color, a - intensity
};


texture2D( 0, float4 ) textureColor;
texture2D( 1, float4 ) textureNormal;
texture2D( 2, float4 ) textureSpecular;

texture2DArray( 3, float ) textureShadowMaps;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void vertex_main( VertexForward In, VertexOutput Out, UniformsPipeline Pipeline )
{
	float4 positionNDC = mul( Pipeline.matrixMVP, float4( In.position, 1.0 ) );
	float4 positionWorld = mul( Pipeline.matrixModel, float4( In.position, 1.0 ) );
	float4 positionView = mul( Pipeline.matrixView, positionWorld );
	Out.position = positionNDC;
	Out.positionWorld = positionWorld;
	Out.positionView = positionView;
	Out.normal = In.normal;
	Out.uv = In.uv;

	float3 normal = In.normal;
	float3 tangent = In.tangent;
	float3 bitangent = cross( normal, tangent );

#if SHADER_HLSL
	Out.matrixTBN = transpose( float3x3( tangent, bitangent, normal ) );
#else
	Out.matrixTBN = float3x3( tangent, bitangent, normal );
#endif
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

float compute_shadows( int cascade, float3 worldPos, float3 normal, UniformsShadows Uniforms )
{
	float2 poisson[12];
	poisson[0] = float2( -0.326, -0.406 );
	poisson[1] = float2( -0.840, -0.074 );
	poisson[2] = float2( -0.696,  0.457 );
	poisson[3] = float2( -0.203,  0.621 );
	poisson[4] = float2(  0.962, -0.195 );
	poisson[5] = float2(  0.473, -0.480 );
	poisson[6] = float2(  0.519,  0.767 );
	poisson[7] = float2(  0.185, -0.893 );
	poisson[8] = float2(  0.507,  0.064 );
	poisson[9] = float2(  0.896,  0.412 );
	poisson[10] = float2( -0.322, -0.933 );
	poisson[11] = float2( -0.792, -0.598 );

	float4 posLS = mul( Uniforms.cascadesMatrixMVP[cascade], float4( worldPos, 1.0 ) );
	posLS.xyz /= posLS.w;
#if !SHADER_HLSL
	posLS.z = posLS.z * 0.5 + 0.5;
#endif

	float2 uv = float2( posLS.x * 0.5 + 0.5, 1.0 - ( posLS.y * 0.5 + 0.5 ) );

	if( uv.x <= 0.001 || uv.x >= 0.999 || uv.y <= 0.001 || uv.y >= 0.999 )
	{
		return 1.0;
	}

	float ndotl = saturate( dot( normal, Uniforms.directionLight ) );

	float minBias   = 0.00002;
	float slopeBias = 0.0005;
	float bias = max( slopeBias * ( 1.0 - ndotl ), minBias );

	float2 texelSize = float2( 1.0 / 4096.0, 1.0 / 4096.0 ); //Uniforms.shadowTexelSize;

	float shadow = 0.0;

	// rotation
	float random = frac( sin( dot( worldPos.xy, float2( 12.9898, 78.233 ) ) ) * 43758.5453 );
	float angle = random * 6.2831853;

	float s = sin( angle );
	float c = cos( angle );
	float2x2 rot = float2x2( c, -s, s, c );

	for( int k = 0; k < 12; k++ )
	{
		float2 offset = mul( rot, poisson[k] ) * texelSize * 2.0;
		float depth = texture_sample_2d_array( textureShadowMaps, uv + offset, cascade ).r;
		shadow += ( posLS.z - bias > depth ) ? 0.0 : 1.0;
	}

	shadow /= 12.0;

	return shadow;
}


void fragment_main( FragmentInput In, FragmentOutput Out, UniformsShadows Uniforms, UniformsLights Lights )
{
	// TODO: Debug Colors
	float4 tints[4];
	tints[0] = float4( 1.0, 0.0, 0.0, 1.0 );
	tints[1] = float4( 0.0, 1.0, 0.0, 1.0 );
	tints[2] = float4( 0.0, 0.0, 1.0, 1.0 );
	tints[3] = float4( 1.0, 0.0, 1.0, 1.0 );
	float4 tint = float4( 1.0, 1.0, 1.0, 1.0 );

	float2 texSize = float2( 128.0, 128.0 );
	float2 uvTexel = floor( In.uv * texSize );
	float2 uvSnapped = ( uvTexel + 0.5 ) / texSize;
	float2 uvDelta = uvSnapped - In.uv;

	float4 matDiffuse = texture_sample_2d( textureColor, In.uv );
	if( matDiffuse.a <= 0.99 ) { discard; }
	float4 matSpecular = texture_sample_2d( textureSpecular, In.uv );
	float4 matNormal = texture_sample_2d( textureNormal, In.uv );

	float3 inNormal = normalize( In.normal.xyz );

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Shadows

	float viewDepth = -In.positionView.z;

	int cascade = 0;
	cascade += int( viewDepth > Uniforms.cascadesDistance[0] );
	cascade += int( viewDepth > Uniforms.cascadesDistance[1] );
	cascade += int( viewDepth > Uniforms.cascadesDistance[2] );
	tint = tints[cascade] * 0.333 * Uniforms.debug;

	float blendRange = 16.0;
	float shadow0 = compute_shadows( cascade, In.positionWorld.xyz, inNormal, Uniforms );
	float shadow1 = compute_shadows( min( cascade + 1, 3 ), In.positionWorld.xyz, inNormal, Uniforms );
	float shadow = lerp( shadow0, shadow1,
		smoothstep( Uniforms.cascadesDistance[cascade] - blendRange, Uniforms.cascadesDistance[cascade], viewDepth ) );

	float brightness = lerp( 0.3, 1.0, shadow );
	bool inShadow = dot( Uniforms.directionLight * -1.0, inNormal ) < 0.0;
	brightness = min( inShadow ? 0.3 : 1.0, brightness );

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Specular

#if 0
	float shine = 51.2;
	float3 normal = normalize( mul( In.matrixTBN, matNormal.xyz * 2.0 - 1.0 ) );
	normal = normalize( floor( normal * 16.0 ) / 16.0 );

	float3 worldPosSnapped =
		In.positionWorld.xyz
		+ ddx( In.positionWorld.xyz ) * ( uvDelta.x / ddx( In.uv.x ) )
		+ ddy( In.positionWorld.xyz ) * ( uvDelta.y / ddy( In.uv.y ) );

	float3 directionView = normalize( Lights.positionEye - worldPosSnapped );

	float4 colorRGBA = float4( 0.0, 0.0, 0.0, 0.0 );

	for( int i = 0; i < 8; i++ )
	{
		float3 directionLight = normalize( Lights.lightPositions[i].xyz - worldPosSnapped );
		float3 directionHalf = normalize( directionLight + directionView );
		float distanceLight = length( Lights.lightPositions[i].xyz - worldPosSnapped );
		float attenuation = 1.0 / ( distanceLight * distanceLight * 0.01 );
		float diffuse = saturate( dot( normal, directionLight ) ) * attenuation;
		float specular = 0.0;//pow( max( dot( normal, directionHalf ), 0.0 ), shine ) * attenuation;
		colorRGBA += Lights.lightColor[i] * matDiffuse * diffuse + Lights.lightColor[i] * matSpecular * specular;
	}

	colorRGBA = max( colorRGBA, pow( matDiffuse.rgba + tint, float4( 2.2, 2.2, 2.2, 2.2 ) ) * brightness );
	float4 colorGamma = pow( colorRGBA, float4( 1.0 / 2.2, 1.0 / 2.2, 1.0 / 2.2, 1.0 / 2.2 ) );
#else
	float4 colorRGBA = pow( matDiffuse.rgba + tint, float4( 2.2, 2.2, 2.2, 2.2 ) ) * brightness;
	float4 colorGamma = pow( colorRGBA, float4( 1.0 / 2.2, 1.0 / 2.2, 1.0 / 2.2, 1.0 / 2.2 ) );
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Out

	float fogStrength = calculate_fog_strength( Lights.positionEye, In.positionWorld.xyz, 16.0, 400.0 );
	float fogShadow = shadow;

	// darken fog when in shadow
	float3 fogColorLit = float3( 1.0, 1.0, 1.0 );
	float3 fogColorShadowed = fogColorLit * 0.75; // tweak

	float3 fogColor = lerp( fogColorShadowed, fogColorLit, fogShadow );

	float3 colorFog = lerp( colorGamma.rgb, fogColor, fogStrength * 0.90 );

	Out.color0 = float4( colorFog, matDiffuse.a );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////