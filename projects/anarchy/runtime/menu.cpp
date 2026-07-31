#include <menu.hpp>

#include <core/list.hpp>

#include <manta/window.hpp>
#include <manta/draw.hpp>
#include <manta/gfx.hpp>
#include <manta/input.hpp>
#include <manta/text.hpp>
#include <manta/ui.hpp>
#include <manta/objects.hpp>
#include <manta/async.hpp>

#include <multiplayer.hpp>
#include <render.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static MenuState STATE_CURRENT = MenuState_None;
static List<MenuState> STATE_HISTORY;
static UIContext UI_CONTEXT;
static AsyncQueue UI_EVENT_QUEUE;

struct MenuStateFunctions
{
	void ( *state_init )() = nullptr;
	void ( *state_free )() = nullptr;
	void ( *state_update )( Delta ) = nullptr;
	void ( *state_draw )( Delta ) = nullptr;
};

extern MenuStateFunctions STATE_FUNCTIONS[MENUSTATE_COUNT]; // fwd declaration

static bool widgetsDirty = true;
static double time = 0.0;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Menu::init()
{
	STATE_HISTORY.init();
	UI_CONTEXT.init();
	UI_EVENT_QUEUE.init();
	Menu::state_goto( MenuState_Main );
	return true;
}


bool Menu::free()
{
	Assert( STATE_CURRENT < MENUSTATE_COUNT );
	if( STATE_FUNCTIONS[STATE_CURRENT].state_free ) { STATE_FUNCTIONS[STATE_CURRENT].state_free(); }
	STATE_HISTORY.free();
	UI_CONTEXT.free();
	UI_EVENT_QUEUE.free();
	return true;
}


void Menu::update( Delta delta )
{
	Assert( STATE_CURRENT < MENUSTATE_COUNT );

	UI_EVENT_QUEUE.update( delta );

	widgetsDirty = WINDOW_DIRTY;
	time += delta;

	if( STATE_FUNCTIONS[STATE_CURRENT].state_update ) { STATE_FUNCTIONS[STATE_CURRENT].state_update( delta ); }
	UI_CONTEXT.update_widgets( delta );
}


void Menu::draw( Delta delta )
{
	Gfx::set_matrix_mvp_2d_orthographic( 0.0f, 0.0f, 1.0f, 0.0f, WINDOW_WIDTH, WINDOW_HEIGHT );
	Assert( STATE_CURRENT < MENUSTATE_COUNT );
	if( STATE_FUNCTIONS[STATE_CURRENT].state_draw ) { STATE_FUNCTIONS[STATE_CURRENT].state_draw( delta ); }
	UI_CONTEXT.render_widgets( delta );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Menu::state_goto( MenuState state )
{
	if( STATE_CURRENT == state ) { return; }
	widgetsDirty = true;
	STATE_HISTORY.add( STATE_CURRENT );
	STATE_FUNCTIONS[STATE_CURRENT].state_free();
	STATE_CURRENT = state;
	STATE_FUNCTIONS[STATE_CURRENT].state_init();
}


void Menu::state_goto_previous()
{
	if( STATE_HISTORY.count() == 0 ) { return; }
	widgetsDirty = true;
	const MenuState state = STATE_HISTORY.at( STATE_HISTORY.count() - 1 );
	STATE_HISTORY.remove( STATE_HISTORY.count() - 1 );
	STATE_FUNCTIONS[STATE_CURRENT].state_free();
	STATE_CURRENT = state;
	STATE_FUNCTIONS[STATE_CURRENT].state_init();
}


MenuState Menu::get_state()
{
	return STATE_CURRENT;
}


void Menu::clear_state_history()
{
	STATE_HISTORY.clear();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct Span
{
	int x1, y1;
	int x2, y2;
	int width() const { return x2 - x1; }
	int height() const { return y2 - y1; }
};


Span span_title( Sprite sprite )
{
	int marginX = static_cast<int>( 48 * WINDOW_SCALE_FACTOR );
	int marginY = static_cast<int>( 16 * WINDOW_SCALE_FACTOR );

	const Assets::SpriteEntry &spriteEntry = Assets::sprite( sprite );
	const float scale = ( WINDOW_WIDTH - marginX * 2.0f ) / spriteEntry.width;

	Span span;
	span.x1 = marginX;
	span.y1 = marginY;
	span.x2 = WINDOW_WIDTH - marginX;
	span.y2 = marginY + static_cast<int>( spriteEntry.height * scale );
	return span;
}


void draw_title( Sprite sprite, Span span )
{
	const Assets::SpriteEntry &spriteEntry = Assets::sprite( sprite );
	const float scale = static_cast<float>( span.x2 - span.x1 ) / spriteEntry.width;

	const GfxSamplerFilteringMode filteringModeCache = Gfx::state().sampler.filterMode;
	Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_LINEAR );
	draw_sprite( sprite, 0, span.x1, span.y1, scale, scale );
	Gfx::sampler_filtering_mode( filteringModeCache );
}


void draw_menu_background()
{
	const Sprite sprite = Sprite::ui_lobby_background;
	const Assets::SpriteEntry &spriteEntry = Assets::sprite( sprite );

	const int windowWidthHalf = WINDOW_WIDTH / 2;
	const int windowHeightHalf = WINDOW_HEIGHT / 2;

	const float scaleX = static_cast<float>( WINDOW_WIDTH ) / spriteEntry.width;
	const float scaleY = static_cast<float>( WINDOW_HEIGHT ) / spriteEntry.height;
	const float scale = scaleX > scaleY ? scaleX : scaleY;

	const int scaledWidthHalf  = ( spriteEntry.width  * scale ) / 2;
	const int scaledHeightHalf = ( spriteEntry.height * scale ) / 2;

	const GfxSamplerFilteringMode filteringModeCache = Gfx::state().sampler.filterMode;
	Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_LINEAR );
	draw_sprite( sprite, 0, windowWidthHalf - scaledWidthHalf, windowHeightHalf - scaledHeightHalf, scale, scale );
	Gfx::sampler_filtering_mode( filteringModeCache );
}


static void draw_label( int x, int y, const Align alignH, const Align alignV, const char *format, ... )
{
	char buffer[256];

	va_list args;
	va_start( args, format );
	vsnprintf( buffer, sizeof( buffer ), format, args );
	va_end( args );

	const int_v2 dimensions = text_dimensions( fnt_iosevka, 12, buffer );

	int offsetX = 0;
	switch( alignH )
	{
		case Align_Center: offsetX = -dimensions.x / 2; break;
		case Align_Right: offsetX = -dimensions.x;  break;
	}

	int offsetY = 0;
	switch( alignV )
	{
		case Align_Middle: offsetY = -dimensions.y / 2; break;
		case Align_Bottom: offsetY = -dimensions.y;  break;
	}

	draw_text( fnt_iosevka, 12, x + offsetX, y + offsetY, c_ltgray, buffer );
}


static void draw_game_info_label()
{
	draw_label( 6, WINDOW_HEIGHT - 16, Align_Left, Align_Top, "Global Anarchy %s", PROJECT_VERSION );
	draw_label( WINDOW_WIDTH - 6, WINDOW_HEIGHT - 16, Align_Right, Align_Top, "%s", "Press '~' To Open Console" );
	//draw_label( WINDOW_WIDTH - 6, WINDOW_HEIGHT - 16, Align_Right, Align_Top, "%s", "Drumlin Studios 2026" );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static ObjectInstance buttonMainConnect;
static ObjectInstance inputMainUsername;
static ObjectInstance inputMainIPPort;
char Menu::inputMainUsernameContents[256] = "";
char Menu::inputMainIPPortContents[256] = "127.0.0.1:25565";

static void widgets_position_main()
{
	auto handleButtonMainConnect = UI_CONTEXT.handle<Object::UIWidget_Button>( buttonMainConnect );
	Assert( handleButtonMainConnect );
	auto handleInputMainUsername = UI_CONTEXT.handle<Object::UIWidget_TextBox>( inputMainUsername );
	Assert( inputMainUsername );
	auto handleInputMainIPPort = UI_CONTEXT.handle<Object::UIWidget_TextBox>( inputMainIPPort );
	Assert( inputMainIPPort );

	char buffer[256];

	TextFormat textInputInput;
	textInputInput.font = fnt_iosevka;
	textInputInput.size = static_cast<int>( 40 * WINDOW_SCALE_FACTOR );
	TextFormat textFormatButton;
	textFormatButton.font = fnt_iosevka;
	textFormatButton.size = static_cast<int>( 40 * WINDOW_SCALE_FACTOR );

	const int widgetWidth = static_cast<int>( 480 * WINDOW_SCALE_FACTOR );
	const int padding = static_cast<int>( 24 * WINDOW_SCALE_FACTOR );
	const int inputWidth = widgetWidth;
	const int inputHeight = static_cast<int>( 96 * WINDOW_SCALE_FACTOR );
	const int buttonWidth = widgetWidth;
	const int buttonHeight = static_cast<int>( 96 * WINDOW_SCALE_FACTOR );

	int yOffset = 0;

	handleInputMainUsername->width = inputWidth;
	handleInputMainUsername->height = inputHeight;
	handleInputMainUsername->set_format_default( textInputInput );
	handleInputMainUsername->get_string( buffer, sizeof( buffer ) );
	handleInputMainUsername->set_string( buffer, textInputInput );
	handleInputMainUsername->x = WINDOW_WIDTH / 2 - inputWidth / 2;
	handleInputMainUsername->y = WINDOW_HEIGHT / 3 + yOffset;
	yOffset += inputHeight + padding;

	handleInputMainIPPort->width = inputWidth;
	handleInputMainIPPort->height = inputHeight;
	handleInputMainIPPort->set_format_default( textInputInput );
	handleInputMainIPPort->get_string( buffer, sizeof( buffer ) );
	handleInputMainIPPort->set_string( buffer, textInputInput );
	handleInputMainIPPort->x = WINDOW_WIDTH / 2 - inputWidth / 2;
	handleInputMainIPPort->y = WINDOW_HEIGHT / 3 + yOffset;
	yOffset += inputHeight + padding;

	handleButtonMainConnect->width = buttonWidth;
	handleButtonMainConnect->height = buttonHeight;
	handleButtonMainConnect->set_label( "Connect", textFormatButton );
	handleButtonMainConnect->x = WINDOW_WIDTH / 2 - buttonWidth / 2;
	handleButtonMainConnect->y = WINDOW_HEIGHT / 3 + yOffset;
	yOffset += inputHeight + padding;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MenuStateFunctions STATE_FUNCTIONS[MENUSTATE_COUNT] =
{
	// MenuState_None
	{
		.state_init = []() { },
		.state_free = []() { },
		.state_update = []( Delta delta ) { },
		.state_draw = []( Delta delta ) { },
	},
	// MenuState_Exit
	{
		.state_init = []() { },
		.state_free = []() { },
		.state_update = []( Delta delta ) { },
		.state_draw = []( Delta delta ) { },
	},
	// MenuState_Login
	{
		.state_init = []() { },
		.state_free = []() { },
		.state_update = []( Delta delta ) { },
		.state_draw = []( Delta delta ) { },
	},
	// MenuState_Main
	{
		.state_init = []()
		{
			buttonMainConnect = UI_CONTEXT.create_widget_button( Object::UIWidget_Button, 0, 0, 256, 96 );
			if( auto handle = UI_CONTEXT.handle<Object::UIWidget_Button>( buttonMainConnect ); handle )
			{
				handle->label = "Connect";
				handle->callbackOnInteract = []( UIContext &, ObjectInstance )
					{
						auto ipPortHandle = UI_CONTEXT.handle<Object::UIWidget_TextBox>( inputMainIPPort );
						if( ipPortHandle )
						{
							ipPortHandle->get_string( Menu::inputMainIPPortContents,
								sizeof( Menu::inputMainIPPortContents ) );
						}

						auto function = ASYNC_EVENT_LAMBDA
						{
							char command[256];
							snprintf( command, sizeof( command ), "connect %s", Menu::inputMainIPPortContents );
							Console::command_execute( command );
							return true;
						};

						UI_EVENT_QUEUE.push_back( AsyncEvent { function } );
					};
			}

			Multiplayer::local_username_validate();
			inputMainUsername = UI_CONTEXT.create_widget_textline( Object::UIWidget_TextBox, 0, 256, 256, 96 );
			if( auto handle = UI_CONTEXT.handle<Object::UIWidget_TextBox>( inputMainUsername ); handle )
			{
				handle->set_filter( Text::filter_ascii );
				handle->set_string( Menu::inputMainUsernameContents );
				handle->limitCharacters = 18;
				handle->hideScrollbars = true;

				handle->callbackOnInteract = []( UIContext &context, ObjectInstance widget )
					{
						auto handle = context.handle<Object::UIWidget_TextBox>( widget );
						if( !handle ) { return; }
						handle->get_string( Menu::inputMainUsernameContents,
							sizeof( Menu::inputMainUsernameContents ) );
					};
			}

			inputMainIPPort = UI_CONTEXT.create_widget_textline( Object::UIWidget_TextBox, 0, 360, 256, 96 );
			if( auto handle = UI_CONTEXT.handle<Object::UIWidget_TextBox>( inputMainIPPort ); handle )
			{
				handle->set_filter( Text::filter_console );
				handle->set_string( Menu::inputMainIPPortContents );
				handle->limitCharacters = 32;
				handle->hideScrollbars = true;
				handle->callbackOnInteract = []( UIContext &context, ObjectInstance widget )
					{
						auto handle = context.handle<Object::UIWidget_TextBox>( widget );
						if( !handle ) { return; }
						handle->get_string( Menu::inputMainIPPortContents,
							sizeof( Menu::inputMainIPPortContents ) );
					};
			}

			widgets_position_main();
		},
		.state_free = []()
		{
			UI_CONTEXT.destroy_widget( inputMainIPPort );
			UI_CONTEXT.destroy_widget( inputMainUsername );
			UI_CONTEXT.destroy_widget( buttonMainConnect );
		},
		.state_update = []( Delta delta )
		{
			if( widgetsDirty ) { widgets_position_main(); }
		},
		.state_draw = []( Delta delta )
		{
			Span s = span_title( Sprite::ui_logo_global_anarchy );
			draw_menu_background();
			draw_title( Sprite::ui_logo_global_anarchy, s );
			draw_game_info_label();
		},
	},
	// MenuState_Error
	{
		.state_init = []() { },
		.state_free = []() { },
		.state_update = []( Delta delta )
		{
			if( Keyboard::check_pressed_any() )
			{
				Menu::state_goto( MenuState_Main );
				Menu::clear_state_history();
			}
		},
		.state_draw = []( Delta delta )
		{
			const int rX1 = static_cast<int>( 64 * WINDOW_SCALE_FACTOR );
			const int rY1 = static_cast<int>( 64 * WINDOW_SCALE_FACTOR );
			const int rX2 = WINDOW_WIDTH - rX1;
			const int rY2 = WINDOW_HEIGHT - rY1;

			auto draw_error_label = []( Font font, int size, Color color, const char *message, int x, int y )
			{
				const int_v2 dimensions = text_dimensions( font, size, message );
				const int textX = static_cast<int>( x - dimensions.x * 0.5f );
				const int textY = static_cast<int>( y - dimensions.y * 0.5f );
				draw_text( font, size, textX, textY, color, message );
			};

			draw_menu_background();
			draw_rectangle( rX1, rY1, rX2, rY2, Color { 0, 0, 0, 200 } );

			const int fontSizeTitle = static_cast<int>( 40 * WINDOW_SCALE_FACTOR );
			draw_error_label( fnt_iosevka, fontSizeTitle, c_white, "Connection Disconnected",
				WINDOW_WIDTH / 2, static_cast<int>( rY1 + 64 * WINDOW_SCALE_FACTOR ) );

			const int fontSizeMessage = static_cast<int>( 32 * WINDOW_SCALE_FACTOR );
			draw_error_label( fnt_iosevka, fontSizeMessage, c_white,
				DISCONNECT_REASON_MESSAGES[Multiplayer::client.disconnectReason],
				WINDOW_WIDTH / 2, static_cast<int>( ( rY1 + rY2 ) * 0.5f ) );

			const int fontSizeAcknowledge = static_cast<int>( 24 * WINDOW_SCALE_FACTOR );
			draw_error_label( fnt_iosevka, fontSizeAcknowledge, c_white, "Press any key to continue.",
				WINDOW_WIDTH / 2, static_cast<int>( rY2 - 64 * WINDOW_SCALE_FACTOR ) );
		},
	},
	// MenuState_Options
	{
		.state_init = []() { },
		.state_free = []() { },
		.state_update = []( Delta delta ) { },
		.state_draw = []( Delta delta ) { },
	},
	// MenuState_Statistics
	{
		.state_init = []() { },
		.state_free = []() { },
		.state_update = []( Delta delta ) { },
		.state_draw = []( Delta delta ) { },
	},
	// MenuState_Servers
	{
		.state_init = []()
		{

		},
		.state_free = []()
		{

		},
		.state_update = []( Delta delta )
		{

		},
		.state_draw = []( Delta delta )
		{
			draw_rectangle( 256, 256, 1024, 1024, c_green );
		},
	},
	// MenuState_Lobby
	{
		.state_init = []() { },
		.state_free = []() { },
		.state_update = []( Delta delta ) { },
		.state_draw = []( Delta delta ) { },
	},
	// MenuState_Loadout
	{
		.state_init = []() { },
		.state_free = []() { },
		.state_update = []( Delta delta ) { },
		.state_draw = []( Delta delta ) { },
	},
	// MenuState_Loading
	{
		.state_init = []() { },
		.state_free = []() { },
		.state_update = []( Delta delta ) { },
		.state_draw = []( Delta delta ) { },
	},
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////