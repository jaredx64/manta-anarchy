#include <particles.hpp>

#include <core/list.hpp>

#include <manta/gfx.hpp>
#include <manta/random.hpp>

#include <camera.hpp>
#include <render.hpp>
#include <gamestate.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct Particle
{
	float_v3 position;
	float_v3 velocity;
	float life;
	float rotation;
	bool alive;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static Random random;
static GfxInstanceBuffer<GfxInstance::ParticleBillboardInstance> instanceBufferParticles;
static constexpr int PARTICLE_COUNT_MAX = 128;
static Particle particles[PARTICLE_COUNT_MAX];
static usize current = 0;

constexpr int SNOWFLAKE_COUNT = 50000;
GfxInstanceBuffer<GfxInstance::SnowflakeInstance> instanceBufferSnow;
static double timeSnow = 0.0;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static Particle *reserve()
{
	if( current == PARTICLE_COUNT_MAX ) { return nullptr; }
	const usize index = current;
	particles[index].alive = true;
	for( ; current < PARTICLE_COUNT_MAX && particles[current].alive; current++ ) { }
	return &particles[index];
}


static void release( usize index )
{
	Assert( index < PARTICLE_COUNT_MAX );
	particles[index].alive = false;
	current = index < current ? index : current;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Particles::init()
{
	instanceBufferParticles.init( PARTICLE_COUNT_MAX, GfxWriteMode_OVERWRITE );
	random.seed( 0x3C428695 );

	if( instanceBufferSnow.is_initialized() ) { instanceBufferSnow.free(); }
	instanceBufferSnow.init( SNOWFLAKE_COUNT, GfxWriteMode_OVERWRITE );
	instanceBufferSnow.write_begin();
	for( u32 i = 0; i < SNOWFLAKE_COUNT; i++ )
	{
		float r0 = random.next_float( 1.0f );
		float r1 = random.next_float( 1.0f );
		float r2 = random.next_float( 1.0f );
		float r3 = random.next_float( 1.0f );
		instanceBufferSnow.write( GfxInstance::SnowflakeInstance { float_v4 { r0, r1, r2, r3 } } );
	}
	instanceBufferSnow.write_end();

	return true;
}


bool Particles::free()
{
	instanceBufferParticles.free();
	if( instanceBufferSnow.is_initialized() ) { instanceBufferSnow.free(); }

	return true;
}


void Particles::update( Delta delta )
{
	for( usize i = 0; i < PARTICLE_COUNT_MAX; i++ )
	{
		Particle &particle = particles[i];
		if( !particle.alive ) { continue; }

		// Movement
		particle.velocity.z -= 20.0f * delta;
		particle.position += particle.velocity * delta;

		// Particle Lifetime
		particle.life -= delta;
		if( particle.life <= 0.0f ) { release( i ); }
	}

	timeSnow += delta * 2.0;
}


void Particles::draw( Delta delta )
{
	static GfxInstance::ParticleBillboardInstance instances[PARTICLE_COUNT_MAX];
	usize current = 0;

	const float_v3 positionEye = float_v3 { camera.position };

	struct ParticleDistance
	{
		usize index;
		float distanceSqr;
	};

	// TODO: sort in static memory
	static List<ParticleDistance> particlesSorted;
	if( !particlesSorted.is_initialized() ) { particlesSorted.init( PARTICLE_COUNT_MAX ); }

	particlesSorted.clear();
	for( usize i = 0; i < PARTICLE_COUNT_MAX; i++ )
	{
		Particle &particle = particles[i];
		if( !particle.alive ) { continue; }
		const float distanceSqr = float_v3_length_sqr( particle.position - positionEye );
		particlesSorted.add( ParticleDistance { i, distanceSqr } );
	}
	particlesSorted.sort( []( ParticleDistance &a, ParticleDistance &b )
		{
			return a.distanceSqr > b.distanceSqr;
		} );

	for( usize i = 0; i < particlesSorted.count(); i++ )
	{
		Particle &particle = particles[particlesSorted[i].index];
		GfxInstance::ParticleBillboardInstance &instance = instances[current];
		instance.position = particle.position;
		instance.scale = 1.0f;
		instance.rotation = particle.rotation;
		instance.alpha = clamp( particle.life / 1.0f, 0.0f, 1.0f );
		current++;
	}

	instanceBufferParticles.write_begin();
	instanceBufferParticles.write( instances, current * sizeof( GfxInstance::ParticleBillboardInstance ) );
	instanceBufferParticles.write_end();

	GfxRenderCommand drawParticles;
	drawParticles.shader( Shader::sh_forward_particle_billboard );
	drawParticles.depth_function( GfxDepthFunction_LESS_EQUALS );
	Gfx::render_command_execute( drawParticles, [&]()
		{
			Gfx::bind_texture( 0, Texture::particle_debris );
			Gfx::set_matrix_mvp( double_m44_build_identity(), camera.matrixView, camera.matrixPerspective );
			Gfx::draw_vertices_instanced( 4, instanceBufferParticles, GfxPrimitiveType_TriangleStrip );
		} );


	if( GameState::levelID == LevelID_Sunizona )
	{
		for( int i = 0; i < 2; i++ )
		{
			for( int j = 0; j < 2; j++ )
			{
				constexpr float cellSize = 512.0f;
				constexpr float cellSizeHalf = cellSize * 0.5f;
				const int cellXCamera = floorf( camera.position.x / cellSize );
				const int cellYCamera = floorf( camera.position.y / cellSize );
				const float cellX = ( cellXCamera + i ) * cellSize;
				const float cellY = ( cellYCamera + j ) * cellSize;
				const float_v3 min = float_v3 { cellX - cellSizeHalf, cellY - cellSizeHalf, -12.0f };
				const float_v3 max = float_v3 { cellX + cellSizeHalf, cellY + cellSizeHalf, 500.0f };

				GfxRenderCommand drawSnow;
				drawSnow.shader( Shader::sh_snow );
				drawSnow.depth_function( GfxDepthFunction_LESS );
				Gfx::render_command_execute( drawSnow, GfxWorkCapture
					{
						GfxUniformBuffer::SnowflakeUniforms.eye =
							float_v3 { camera.position.x, camera.position.y, camera.position.z };
						GfxUniformBuffer::SnowflakeUniforms.time = timeSnow;
						GfxUniformBuffer::SnowflakeUniforms.volumeXYZMin = min;
						GfxUniformBuffer::SnowflakeUniforms.fadeDistanceStart = 128.0f;
						GfxUniformBuffer::SnowflakeUniforms.volumeXYZMax = max;
						GfxUniformBuffer::SnowflakeUniforms.fadeDistanceEnd = 256.0f;

						GfxUniformBuffer::SnowflakeUniforms.upload();

						Gfx::bind_texture( 0, Texture::tex_snowflake );
						Gfx::bind_texture( 1, Texture::heightmap_sunizona );
						Gfx::draw_vertices_instanced( 4, instanceBufferSnow, GfxPrimitiveType_TriangleStrip );
					} );
			}
		}
	}
}


void Particles::create( float_v3 position, float_v3 velocity, float rotation )
{
	Particle *particle = reserve();
	if( particle == nullptr ) { return; }

	particle->position = position;
	particle->velocity = velocity;
	particle->rotation = rotation;
	particle->life = 1.0f;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////