#include <shader_api.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

float calculate_fog_strength( float3 positionEyeWorld, float3 positionFragmentWorld, float start, float end )
{
	float depth = length( positionFragmentWorld - positionEyeWorld );
	float falloffDistance = 1.0 - saturate( ( end - depth ) / ( end - start ) );
	float falloffHeight = ( 1.0 - pow( clamp( positionFragmentWorld.z / 128.0, 0.0, 1.0 ), 0.5 ) );
	return falloffDistance * falloffHeight;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////