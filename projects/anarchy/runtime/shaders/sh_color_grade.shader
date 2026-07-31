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

uniform_buffer( 1 ) ColorGrade
{
	float hue;           //  0.0 to 1.0 - Default: 1.0
	float hueMergeRatio; //  0.0 to 1.0 - Default: 0.0
	float saturation;    //  0.0 to 2.0 - Default: 1.0
	float brightness;    //  0.0 to 2.0 - Default: 1.0
	float contrast;      //  0.0 to 2.0 - Default: 1.0
};

texture2D( 0, float4 ) texture0; // Color

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void vertex_main( BuiltinVertex In, VertexOutput Out, UniformsPipeline Pipeline )
{
	Out.position = mul( Pipeline.matrixMVP, float4( In.position, 1.0 ) );
	Out.uv = In.uv;
	Out.color = In.color;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

float3 convert_RGB_to_HSL( float3 color )
{
	float3 outHSL = float3( 0.0, 0.0, 0.0 );
	float rgbMin = min( min( color.r, color.g ), color.b );
	float rgbMax = max( max( color.r, color.g ), color.b );
	float delta = rgbMax - rgbMin;

	// Luminance
	outHSL.z = ( rgbMax + rgbMin ) * 0.5;

	// Saturation
	if( outHSL.z < 0.5 )
	{
		outHSL.y = delta / ( rgbMax + rgbMin );
	}
	else
	{
		outHSL.y = delta / ( 2.0 - rgbMax - rgbMin );
	}

	// Hue
	float deltaR = ( ( ( rgbMax - color.r ) / 6.0 ) + ( delta * 0.5 ) ) / delta;
	float deltaG = ( ( ( rgbMax - color.g ) / 6.0 ) + ( delta * 0.5 ) ) / delta;
	float deltaB = ( ( ( rgbMax - color.b ) / 6.0 ) + ( delta * 0.5 ) ) / delta;

	if( color.r == rgbMax )
	{
		outHSL.x = deltaB - deltaG;
	}
	else if( color.g == rgbMax )
	{
		outHSL.x = ( 1.0 / 3.0 ) + deltaR - deltaB;
	}
	else if( color.b == rgbMax )
	{
		outHSL.x = ( 2.0 / 3.0 ) + deltaG - deltaR;
	}

	// Wrap within 0.0 - 1.0 range
	outHSL.x = outHSL.x + ( 1.0 * float( outHSL.x < 0.0 ) ) - ( 1.0 * float( outHSL.x > 1.0 ) );

	// Return HSL
	return outHSL;
}

float convert_Hue_to_RGB( float f1, float f2, float hue )
{
	// Wrap within 0.0 - 1.0 range
	hue = hue + ( 1.0 * float( hue < 0.0 ) ) - ( 1.0 * float( hue > 1.0 ) );

	// Convert to RGB
	float outRGB;

	if( ( 6.0 * hue ) < 1.0 )
	{
		outRGB = f1 + ( f2 - f1 ) * 6.0 * hue;
	}
	else if( ( 2.0 * hue ) < 1.0 )
	{
		outRGB = f2;
	}
	else if( ( 3.0 * hue ) < 2.0 )
	{
		outRGB = f1 + ( f2 - f1 ) * ( ( 2.0 / 3.0 ) - hue ) * 6.0;
	}
	else
	{
		outRGB = f1;
	}

	// Return RGB
	return outRGB;
}


float3 convert_HSL_to_RGB( float3 hsl )
{
	if( hsl.y <= 0.0 ) { return float3( hsl.z, hsl.z, hsl.z ); }

	float f2 = float( hsl.z < 0.5 ) * ( hsl.z * ( 1.0 + hsl.y ) ) +
		float( hsl.z >= 0.5 ) * ( hsl.z + hsl.y - ( hsl.y * hsl.z ) );
	float f1 = 2.0 * hsl.z - f2;

	float3 outRGB = float3( hsl.z, hsl.z, hsl.z );
	outRGB.r = convert_Hue_to_RGB( f1, f2, hsl.x + ( 1.0 / 3.0 ) );
	outRGB.g = convert_Hue_to_RGB( f1, f2, hsl.x );
	outRGB.b = convert_Hue_to_RGB( f1, f2, hsl.x - ( 1.0 / 3.0 ) );
    return outRGB;
}


void fragment_main( FragmentInput In, FragmentOutput Out, ColorGrade CG )
{
	float4 baseRGB = texture_sample_2d( texture0, In.uv );
	if( baseRGB.a < 0.1 ) { discard; }
	baseRGB.rgb *= In.color.rgb;

    // Convert base RGB to HSL
    float3 outHSL = convert_RGB_to_HSL( baseRGB.rgb );

    // Shift Saturation
    outHSL.g = saturate( outHSL.g - ( 1.0 - CG.saturation ) );
	baseRGB.rgb = convert_HSL_to_RGB( outHSL );

    // Set Hue
    outHSL.r = CG.hue;

	// Convert HSL back to RGB
    float3 outRGB = convert_HSL_to_RGB( outHSL );

    // Merge baseRGB and outRGB
   	outRGB = lerp( baseRGB.rgb, outRGB, CG.hueMergeRatio );

    // Apply brightness and contrast
    outRGB = ( ( outRGB - float3( 0.5, 0.5, 0.5 ) ) * CG.contrast ) + float3( 0.5, 0.5, 0.5 );
    outRGB += CG.brightness - 1.0;
    outRGB = saturate( outRGB );

	// Output
	Out.color = float4( outRGB, baseRGB.a ) * In.color;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////