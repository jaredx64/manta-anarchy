#include <manta/engine.hpp>

#include <core/math.hpp>
#include <core/string.hpp>

#include <manta/objects.hpp>
#include <manta/random.hpp>
#include <manta/time.hpp>
#include <manta/window.hpp>
#include <manta/input.hpp>
#include <manta/gfx.hpp>
#include <manta/draw.hpp>
#include <manta/fonts.hpp>
#include <manta/console.hpp>
#include <manta/profiler.hpp>

#include <multiplayer.hpp>
#include <chat.hpp>
#include <menu.hpp>
#include <render.hpp>
#include <player.hpp>
#include <weapons.hpp>
#include <particles.hpp>
#include <tracers.hpp>
#include <audio.hpp>
#include <gamestate.hpp>
#include <utility.hpp>
#include <client.hpp>
#include <server.hpp>
#include <movement.hpp>
#include <minimap.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool HIDE_UI = false;
DVAR( HIDE_UI );

static Ticker ticks;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Project
{
	bool init( int argc, char **argv )
	{
		multilauncher_init( argc, argv );
		ErrorReturnIf( !Multiplayer::init(), false, "%s: failed to initialize Network system!", BUILD_PROJECT );
		ErrorReturnIf( !Chat::init(), false, "%s: failed to initialize Chat system!", BUILD_PROJECT );
		ErrorReturnIf( !Menu::init(), false, "%s: failed to initialize Menu system!", BUILD_PROJECT );
		ErrorReturnIf( !Render::init(), false, "%s: failed to initialize Render system!", BUILD_PROJECT );
		ErrorReturnIf( !Players::init(), false, "%s: failed to initialize Player system!", BUILD_PROJECT );
		ErrorReturnIf( !Weapons::init(), false, "%s: failed to initialize Weapons system!", BUILD_PROJECT );
		ErrorReturnIf( !Particles::init(), false, "%s: failed to initialize Particles system!", BUILD_PROJECT );
		ErrorReturnIf( !Tracers::init(), false, "%s: failed to initialize Tracers system!", BUILD_PROJECT );
		ErrorReturnIf( !Audio::init(), false, "%s: failed to initialize Audio system!", BUILD_PROJECT );
		ErrorReturnIf( !GameState::init(), false, "%s: failed to initialize GameState system!", BUILD_PROJECT );
		ErrorReturnIf( !Minimap::init(), false, "%s: failed to initialize Minimap system!", BUILD_PROJECT );
		movement_init();

		Console::command_init( "exit", "Terminates the application", CONSOLE_COMMAND_LAMBDA
			{
				Engine::exit();
			} );

	#ifdef HEADLESS_SERVER
		Console::command_execute( "host" );
	#endif

		ticks.start();

		return true;
	}

	bool free()
	{
		ErrorReturnIf( !Minimap::free(), false, "%s: failed to free Minimap system!", BUILD_PROJECT );
		ErrorReturnIf( !GameState::free(), false, "%s: failed to free GameState system!", BUILD_PROJECT );
		ErrorReturnIf( !Audio::free(), false, "%s: failed to free Audio system!", BUILD_PROJECT );
		ErrorReturnIf( !Tracers::free(), false, "%s: failed to free Tracer system!", BUILD_PROJECT );
		ErrorReturnIf( !Particles::free(), false, "%s: failed to free Particle system!", BUILD_PROJECT );
		ErrorReturnIf( !Weapons::free(), false, "%s: failed to free Weapon system!", BUILD_PROJECT );
		ErrorReturnIf( !Players::free(), false, "%s: failed to free Player system!", BUILD_PROJECT );
		ErrorReturnIf( !Render::free(), false, "%s: failed to free Render system!", BUILD_PROJECT );
		ErrorReturnIf( !Menu::free(), false, "%s: failed to free Menu system!", BUILD_PROJECT );
		ErrorReturnIf( !Chat::free(), false, "%s: failed to free Chat system!", BUILD_PROJECT );
		ErrorReturnIf( !Multiplayer::free(), false, "%s: failed to free Network system!", BUILD_PROJECT );
		return true;
	}

	void update( Delta delta )
	{
		multilauncher_apply();

		// Control Keys
		if( Keyboard::check_pressed( vk_escape ) )
		{
			if( Multiplayer::is_client() || Multiplayer::is_server() )
			{
				Console::command_execute( "disconnect" );
			}
			else
			{
				Engine::exit();
			}
		}
		if( Keyboard::check_pressed( vk_f4 ) ) { Window::set_fullscreen( !Window::fullscreen ); }
		if( Keyboard::check_pressed( vk_f1 ) ) { HIDE_UI = !HIDE_UI; }

		// Mouse Visibility
		const bool cursorIsVisible = Console::is_open() || Chat::input_is_active() ||
			Menu::get_state() != MenuState_None || !camera.mouselook;
		Window::show_cursor( cursorIsVisible );

		// Update
		Multiplayer::update( delta );
		Menu::update( delta );
		Audio::update( delta );
		Particles::update( delta );

		Players::update( delta );
		//int numTicks = clamp( ticks.tick( 1000.0 / 100.0 ), 0, 8 );
		//PrintLn( "%d", numTicks );
		//for( int i = 0; i < numTicks; i++ )
		//{
		//	Players::update( 1.0 / 100.0 );
		//}

		Render::update( delta );
		Chat::update( delta );
		Chat::input_process();

	#if GRAPHICS_ENABLED
		// Render
		Gfx::frame_begin();
		{
			// Scene
			Render::draw( delta );

			// UI
			Gfx::set_matrix_mvp_2d_orthographic( 0.0f, 0.0f, 1.0f, 0.0f, WINDOW_WIDTH, WINDOW_HEIGHT );
			Weapons::draw_ui_reticle( delta );
			GameState::killfeed_draw( delta );
			GameState::scoreboard_draw( delta );

			if( !HIDE_UI )
			{
				// FPS
				draw_text_f( fnt_iosevka, 20, 8.0f, 8.0f, c_white, "FPS: %d", Frame::fps );

				/*
				if( Multiplayer::is_client() )
				{
					draw_text_f( fnt_iosevka, 20, 8.0f, 48.0f, c_white, "Time: %.2f",
						Multiplayer::client.timeConnected.s() );
				}
				*/

				// Axis
				const int axisSize = 128;
				const int axisX = 8;
				const int axisY = WINDOW_HEIGHT - axisSize - 8;
				const float_v3 axisForward = camera.forward;
				const float_v3 axisUp = float_v3 { 0.0, 0.0, 1.0 };
				const Color axisBackground = Color { 0, 0, 0, 100 };
				draw_axis_3d( axisX, axisY, axisSize, axisSize, axisForward, axisUp, axisBackground );

				// Ping / Connections
				draw_text_f( fnt_iosevka, 16, axisX, axisY - 20 * 1, c_yellow, "Connections: %llu/32",
				Players::states.count() );
				if( Multiplayer::is_client() )
				{
					draw_text_f( fnt_iosevka, 16, axisX, axisY - 20 * 2, c_yellow, "Ping: %d ms",
						static_cast<int>( Multiplayer::client.ping ) );
				}

				// Text
				const int textX = axisX + axisSize + 8;
				const int textY = WINDOW_HEIGHT - 8;
				draw_text_f( fnt_iosevka.bold(), 16, textX, textY - 20 * 4, c_white, "Pos: %.1f, %.1f, %.1f",
					camera.position.x, camera.position.y, camera.position.z );
				draw_text_f( fnt_iosevka, 16, textX, textY - 20 * 3, c_white, "Vel: %.2f, %.2f, %.2f",
					camera.velocity.x, camera.velocity.y, camera.velocity.z );
				draw_text_f( fnt_iosevka, 16, textX, textY - 20 * 2, c_white, "Fwd: %.2f, %.2f, %.2f",
					camera.forward.x, camera.forward.y, camera.forward.z );
				draw_text_f( fnt_iosevka, 16, textX, textY - 20 * 1, c_white, "FOV: %.2f°",
					camera.fov );

				if( !camera.mouselook )
				{
					const char *message = "Mouselook Disabled - Press 'M' to enable!";
					const int_v2 dimensions = text_dimensions( fnt_iosevka, 32, message );

					const int x1 = static_cast<int>( WINDOW_WIDTH * 0.5f - dimensions.x * 0.5f );
					const int x2 = x1 + dimensions.x;
					const int y1 = static_cast<int>( WINDOW_HEIGHT - WINDOW_HEIGHT * 0.33f );
					const int y2 = y1 + dimensions.y;

					draw_rectangle( x1 - 6, y1 - 6, x2 + 6, y2 + 6, Color { 0, 0, 0, 127 } );
					draw_text( fnt_iosevka, 32, x1, y1, c_yellow, message );
				}

				if( NOCLIP )
				{
					const char *message = "NOCLIP";
					const int_v2 dimensions = text_dimensions( fnt_iosevka, 32, message );

					const int x1 = static_cast<int>( WINDOW_WIDTH * 0.5f - dimensions.x * 0.5f );
					const int x2 = x1 + dimensions.x;
					const int y1 = static_cast<int>( WINDOW_HEIGHT - WINDOW_HEIGHT * 0.2f );
					const int y2 = y1 + dimensions.y;

					draw_rectangle( x1 - 6, y1 - 6, x2 + 6, y2 + 6, Color { 0, 0, 0, 127 } );
					draw_text( fnt_iosevka, 32, x1, y1, c_yellow, message );
				}

				/*
				int offsetY = 0;
				for( auto &pk : Players::states )
				{
					draw_text_f( fnt_iosevka, 20, 256, 16 + offsetY, c_red, "%u: %f", pk.key, pk.value.input.yaw );
					offsetY += 32;
				}
				*/

				// MINIMAP
				Minimap::draw( delta );
			}

			// Menu
			Chat::draw( delta );
			Menu::draw( delta );

			// Console & Profiler
			PROFILING( CoreProfiler::PROFILER.draw( delta ) );
			Console::backgroundAlpha = 0.5f;
			Console::logAlpha = 0.0f;
			Console::draw( delta );
		}
		Gfx::frame_end();
	#endif
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static ProjectCallbacks callbacks { Project::init, Project::free, Project::update };

#if PIPELINE_OS_WINDOWS
int WinMain( HINSTANCE, HINSTANCE, LPSTR, int ) { return Engine::main( __argc, __argv, callbacks ); }
#else
int main( int argc, char **argv ) { return Engine::main( argc, argv, callbacks ); }
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////