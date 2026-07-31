#include <audio.hpp>

#include <manta/time.hpp>
#include <manta/random.hpp>
#include <manta/console.hpp>

#include <player.hpp>
#include <multiplayer.hpp>
#include <render.hpp>
#include <level.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define AUDIO_REVERB ( 0 )

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

AudioContext Audio::stereo;
AudioContext Audio::world;
AudioContext Audio::ui;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////0x3581386A

static CommandHandle CMD_AUDIO_VOLUME;
static float AUDIO_VOLUME = 1.0f;
static Random random;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Audio::init()
{
	stereo.init();
	world.init();
	ui.init();

	CMD_AUDIO_VOLUME = Console::command_init( "volume <value>", "Change audio volume", CONSOLE_COMMAND_LAMBDA
		{
			AUDIO_VOLUME = clamp( Console::get_parameter_float( 0, AUDIO_VOLUME ), 0.0f, 2.0f );
			stereo->set_gain( AUDIO_VOLUME, 250 );
			world->set_gain( AUDIO_VOLUME, 250 );
			ui->set_gain( AUDIO_VOLUME, 250 );
			Console::Log( c_white, "Volume set to %.2f", AUDIO_VOLUME );
		} );

	random.seed( 0x693D1D51 );

	return true;
}


bool Audio::free()
{
	Console::command_free( CMD_AUDIO_VOLUME );

	ui.free();
	world.free();
	stereo.free();

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#if AUDIO_REVERB
static float audioWet = 0.0f;
DVAR( audioWet );
static float audioDry = 0.0f;
DVAR( audioDry );
static float audioSize = 1.0f;
DVAR( audioSize );
static float audioWidth = 1.0f;
DVAR( audioWidth );
#endif


void Audio::update( Delta delta )
{
#if AUDIO_REVERB
	static Ticker ticker;
	if( ticker.tick( 500 ) )
	{
		Timer timer;
		timer.start();

		constexpr int RAY_COUNT = 50;
		int numRaysCollided = 0;
		for( int i = 0; i < RAY_COUNT; i++ )
		{
			float_r3 ray;
			float_r3::hit hit;
			ray.origin = float_v3 { camera.position };
			ray.vector = float_v3_normalize( float_v3
				{
					random.next_float( -1.0f, 1.0f ),
					random.next_float( -1.0f, 1.0f ),
					random.next_float( -1.0f, 1.0f ),
				} );

			if( level.collision.raycast_partitions( ray, hit ) )
			{
				if( hit.distance < 200.0f ) { numRaysCollided++; }
			}

			const float reverb = ( numRaysCollided - 10 ) / 40.0f;
			world->set_reverb_size( reverb * 0.5, 500 );
			world->set_reverb_width( audioWidth );
		}

		timer.stop();
	}
#endif

	static Ticker tickerLowpass;
	if( tickerLowpass.tick( 200 ) )
	{
		if( Multiplayer::is_client() )
		{
			const float cutoff = Players::get_player_state( Multiplayer::local_handle() ).alive ? 30000.0f : 800.0f;
			stereo->set_lowpass_cutoff( cutoff, 200 );
			world->set_lowpass_cutoff( cutoff, 200 );
		}
	}

	stereo.set_listener( camera.forward.x, camera.forward.y, camera.forward.z,
		0.0f, 0.0f, 1.0f );
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////