#include <tracers.hpp>

#include <core/debug.hpp>

#include <vendor/new.hpp>

#include <manta/3d.hpp>
#include <manta/random.hpp>

#include <utility.hpp>
#include <model.hpp>
#include <render.hpp>
#include <particles.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct Tracer
{
	float_v3 position = float_v3 { 0.0f, 0.0f, 0.0f };
	float_v3 direction = float_v3 { 0.0f, 0.0f, 0.0f };
	bool alive = false;
};

constexpr float TRACER_SPEED = 1500.0f;
constexpr float TRACER_LENGTH_SQR = TRACER_SPEED * TRACER_SPEED;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

constexpr usize TRACER_COUNT_MAX = 128;

static Tracer tracers[TRACER_COUNT_MAX];
static usize current = 0;
static Random random;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Tracers::init()
{
	for( usize i = 0; i < TRACER_COUNT_MAX; i++ ) { new ( &tracers[i] ) Tracer(); }
	current = 0;
	return true;
}


bool Tracers::free()
{
	return true;
}


void Tracers::update( Delta delta )
{
	for( usize i = 0; i < TRACER_COUNT_MAX; i++ )
	{
		Tracer &tracer = tracers[i];
		if( !tracer.alive ) { continue; }
		tracer.position += tracer.direction * TRACER_SPEED * delta;

		const float_v3 *vertices = level.collision.vertices.data;

		float_r3::hit hit;
		const float_r3 ray = float_r3 { tracer.position, tracer.direction };
		if( level.collision.raycast_partitions( ray, hit ) )
		{
			if( hit.distance < TRACER_SPEED * delta )
			{
				level.collision.raycast( ray, hit );
				float_v3 normal = triangle_calculate_normal_3d( vertices[hit.triangleID * 3 + 0],
					vertices[hit.triangleID * 3 + 1], vertices[hit.triangleID * 3 + 2] );
				if( normal.dot( ray.vector ) > 0.0f ) { normal *= -1.0f; }

				const float_v3 reflect = float_v3_reflect( ray.vector, normal );

				for( int i = 0; i < 20; i++ )
				{
					float_v3 velocity = reflect;
					velocity.x += random.next_float( -0.5f, 0.5f );
					velocity.y += random.next_float( -0.5f, 0.5f );
					velocity.z += random.next_float( -0.5f, 0.5f );
					velocity *= 20.0f;
					const float rotation = random.next_float( 0.0f, 2 * PI_F );
					Particles::create( tracer.position + tracer.direction * hit.distance, velocity, rotation );
				}

				Tracers::destroy( i );
			}
		}

		if( float_v3_distance_sqr( tracer.position, camera.position ) > 4096.0f * 4096.0f )
		{
			Tracers::destroy( i );
		}
	}
}


void Tracers::draw( Delta delta )
{
	for( usize i = 0; i < TRACER_COUNT_MAX; i++ )
	{
		Tracer &tracer = tracers[i];
		if( !tracer.alive ) { continue; }

		draw_line_3d( tracer.position,
			tracer.position + tracer.direction * TRACER_SPEED * delta * 1.5f, 3,
			c_orange, c_yellow );
	}
}


usize Tracers::create( float_v3 position, float_v3 direction )
{
	if( current == TRACER_COUNT_MAX ) { return USIZE_MAX; }
	const usize index = current;
	tracers[index].alive = true;
	tracers[index].position = position;
	tracers[index].direction = direction;
	for( ; current < TRACER_COUNT_MAX && tracers[current].alive; current++ ) { }
	return index;
}


void Tracers::destroy( usize index )
{
	Assert( index < TRACER_COUNT_MAX );
	tracers[index].alive = false;
	current = min( index, current );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////