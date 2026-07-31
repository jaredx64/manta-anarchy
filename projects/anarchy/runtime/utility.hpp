#pragma once

#include <core/types.hpp>
#include <core/math.hpp>
#include <core/color.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern void multilauncher_init( int argc, char **argv );
extern void multilauncher_apply();

extern void draw_line_3d( float_v3 p1, float_v3 p2, int thickness, Color c1, Color c2 );
extern void draw_line_3d( double_v3 p1, double_v3 p2, int thickness, Color c1, Color c2 );

extern void draw_sphere_3d( float_v3 center, float radius, Color color,
	bool outline = false, bool depth = true );
extern void draw_capsule_3d( float_v3 p1, float_v3 p2, float radius, Color color,
	bool outline = false, bool depth = true );

extern bool ray_intersect_sphere( const float_r3 &ray, const float_v3 &center, float radius );
extern bool sphere_contains_point( const float_v3 &point, const float_v3 &center, float radius );

extern bool ray_intersect_capsule( const float_r3 &ray, const float_v3 &p1, const float_v3 &p2, float radius );
extern bool capsule_contains_point( const float_v3 &point, const float_v3 &p1, const float_v3 &p2, float radius );

extern bool value_is_finite( double value );
extern bool vector_is_finite( const float_v3 &vector );
extern bool vector_is_finite( const double_v3 &vector );

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////