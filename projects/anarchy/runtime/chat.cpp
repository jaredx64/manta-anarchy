#include <chat.hpp>

#include <core/list.hpp>
#include <core/string.hpp>

#include <manta/objects.hpp>
#include <manta/text.hpp>
#include <manta/window.hpp>
#include <manta/gfx.hpp>
#include <manta/random.hpp>

#include <multiplayer.hpp>
#include <client.hpp>
#include <server.hpp>
#include <menu.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CHAT_HISTORY_COUNT ( 64 )

static int chatboxWidth = 512;
static int chatboxHeight = 480;

static Font chatboxFont = fnt_iosevka;
static int chatboxFontSize = 20;

constexpr double cooldownTimeSeconds = 1.0;
static Timer cooldownTime;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct Chatline
{
	Text contents;
	double life;
};

static List<Chatline> chatlines;
static GfxRenderTarget rtChatbox;

static Keyboard keyboard;
static Mouse mouse;
static TextEditor input;
static String message;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Chat::init()
{
	GfxRenderTargetDescription rtChatboxDesc;
	rtChatboxDesc.colorFormat = GfxColorFormat_R8G8B8A8_FLOAT;
	rtChatbox.init( chatboxWidth, chatboxHeight, rtChatboxDesc );
	chatlines.init( CHAT_HISTORY_COUNT );
	cooldownTime.start();

	// Initialize TextEditor
	TextFormat formatInput;
	formatInput.font = chatboxFont;
	formatInput.size = chatboxFontSize;
	input.allowNewlines = false;
	input.allowTabs = false;
	input->filter = Text::filter_ascii_network_safe;
	input->limitCharacters = ( CHATBOX_MESSAGE_LENGTH / sizeof( u32 ) ) - 1;
	input->pageWidth = chatboxWidth;
	input->defaultFormat = formatInput;

	return true;
}


bool Chat::free()
{
	chatlines.free();
	rtChatbox.free();

	return true;
}


void Chat::clear()
{
}


void Chat::update( Delta delta )
{
	// Chatline Fade
	for( usize i = 0; i < chatlines.count(); i++ )
	{
		if( chatlines[i].life > 0.0 ) { chatlines[i].life -= delta; }
	}

	// Send Messages
	if( cooldownTime.s() > cooldownTimeSeconds && message.length_codepoints() != 0 )
	{
		static char buffer[CHATBOX_MESSAGE_LENGTH];
		memset( buffer, 0, sizeof( buffer ) );
		snprintf( buffer, sizeof( buffer ), "%s", message.cstr() );

		if( Multiplayer::is_client() ) { Client::send_packet_chat( buffer ); }
		if( Multiplayer::is_server() ) { Server::send_packet_chat( 0, buffer ); }

		message.clear();
		cooldownTime.start();
	}
}


void Chat::draw( Delta delta )
{
	const int rootX = 16;
	const int rootY = Window::height_logical() - 256;
	const int chatboxBorder = 8;

	// Chatbox Render Target
	GfxRenderPass passChatbox;
	passChatbox.target( 0, rtChatbox );
	Gfx::render_pass_begin( passChatbox );
	{
		Gfx::clear_color( Color { 0, 0, 0, 0 } );

		GfxRenderCommand drawChatlines;
		drawChatlines.shader( Shader::sh_chatbox );
		drawChatlines.blend_mode_color( GfxBlendFactor_ONE, GfxBlendFactor_INV_SRC_ALPHA, GfxBlendOperation_ADD );
		drawChatlines.blend_mode_alpha( GfxBlendFactor_ONE, GfxBlendFactor_INV_SRC_ALPHA, GfxBlendOperation_ADD );
		Gfx::render_command_execute( drawChatlines, [&]()
			{
				int offsetX = chatboxBorder;
				int offsetY = chatboxBorder;
				for( int i = chatlines.count() - 1; i >= 0; i-- )
				{
					Chatline &chatline = chatlines[i];
					const int_v2 chatlineDimensions = chatline.contents.get_dimensions();
					const float alpha = Chat::input_is_active() ?
						1.0f : static_cast<float>( clamp( chatline.life, 0.0, 1.0 ) );
					chatline.contents.draw( offsetX, chatboxHeight - offsetY - chatlineDimensions.y, alpha );
					offsetY += chatlineDimensions.y + 8;
				}
			} );
	}
	Gfx::render_pass_end( passChatbox );

	// Input Line
	const int_v2 arrowDimensions = text_dimensions( chatboxFont, chatboxFontSize, "> " );
	if( Chat::input_is_active() )
	{
		const int_v2 inputDimensions = input->get_dimensions();

		const int bgX1 = rootX - 8;
		const int bgY1 = rootY - 6;
		const int bgX2 = rootX + arrowDimensions.x + chatboxWidth + 8;
		const int bgY2 = rootY + inputDimensions.y + 6;
		draw_rectangle( bgX1, bgY1, bgX2, bgY2, Color { 0, 0, 0, 127 } );

		draw_text( chatboxFont, chatboxFontSize, rootX, rootY + 4, c_white, "> " );
		input.screenX = rootX + arrowDimensions.x;
		input.screenY = rootY;
		input.draw( delta, rootX + arrowDimensions.x, rootY );
	}
	else if( cooldownTime.s() < cooldownTimeSeconds && message.length_codepoints() != 0 )
	{
		draw_text_f( chatboxFont, chatboxFontSize, rootX, rootY + 4, c_red, "Chat cooldown %.1f...",
			cooldownTimeSeconds - cooldownTime.s() );
	}

	// Chatbox Composite
	GfxRenderCommand drawChatbox;
	drawChatbox.shader( Shader::sh_chatbox_composite );
	drawChatbox.blend_mode_color( GfxBlendFactor_ONE, GfxBlendFactor_INV_SRC_ALPHA, GfxBlendOperation_ADD  );
	drawChatbox.blend_mode_alpha( GfxBlendFactor_ONE, GfxBlendFactor_INV_SRC_ALPHA, GfxBlendOperation_ADD  );
	Gfx::render_command_execute( drawChatbox, [&]()
		{
			GfxUniformBuffer::UniformsChatbox.texelSize.x = 1.0f / rtChatbox.width;
			GfxUniformBuffer::UniformsChatbox.texelSize.y = 1.0f / rtChatbox.height;
			GfxUniformBuffer::UniformsChatbox.upload();

			Gfx::set_matrix_mvp_2d_orthographic( 0.0f, 0.0f, 1.0f, 0.0f,
				Window::width_logical(), Window::height_logical() );
			Gfx::bind_texture( 0, rtChatbox.textureColor );

			const int rtX = rootX + arrowDimensions.x - chatboxBorder;
			const int rtY = rootY - rtChatbox.height - 4;
			draw_render_target( rtChatbox, rtX + 1, rtY + 1, 1.0f, 1.0f, Color { 0, 0, 0, 150 } );
			draw_render_target( rtChatbox, rtX + 0, rtY + 0, 1.0f, 1.0f, c_white );
		} );
}


void Chat::input_process()
{
	// NOTE: This must be called at the end of the frame, in order to capture control of the
	// mouse & keyboard!

	const MultiplayerState multiplayerState = Multiplayer::state;
	const MenuState menuState = Menu::get_state();

	// Enable Input
	if( Keyboard::check_pressed( vk_enter ) && message.length_codepoints() == 0 &&
		multiplayerState != MultiplayerState_Null && menuState == MenuState_None )
	{
		input.caret_set_position_start();
		Chat::input_begin();
		Keyboard::clear();
		Mouse::clear();
	}

	// Capture Keyboard & Mouse
	if( Chat::input_is_active() )
	{
		Keyboard::set_active( keyboard );
		Mouse::set_active( mouse );
	}

	// Disable Input
	if( Chat::input_is_active() )
	{
		if( multiplayerState == MultiplayerState_Null || menuState != MenuState_None )
		{
			Chat::input_end();
			Keyboard::clear();
			Mouse::clear();
			input.clear();
			message.clear();
		}

		if( Keyboard::check_pressed( vk_enter ) )
		{
			Chat::input_end();
			Keyboard::clear();
			Mouse::clear();

			input->string( message );
			input->clear();
			message.trim();
		}

		if( Keyboard::check_pressed( vk_escape ) )
		{
			// Escape -- do not send
			Chat::input_end();
			Keyboard::clear();
			Mouse::clear();
			input->clear();
		}
	}
}


void Chat::input_begin()
{
	if( CoreText::ACTIVE_TEXT_EDITOR == &input ) { return; }
	input.activate();
	input.caret_set_position( input->length() );
}


void Chat::input_end()
{
	if( CoreText::ACTIVE_TEXT_EDITOR != &input ) { return; }
	input.deactivate();
	input.caret_reset_selection();
}


bool Chat::input_is_active()
{
	return CoreText::ACTIVE_TEXT_EDITOR == &input;
}


void Chat::input_draw( int x, int y, Delta delta )
{

}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Chat::add_message( NetworkConnectionHandle handle, const char *message, Color color )
{
	if( !message || message[0] == '\0' ) { return; }
	if( chatlines.count() == CHAT_HISTORY_COUNT ) { chatlines.remove( 0 ); }

	TextFormat formatMessage;
	formatMessage.font = chatboxFont;
	formatMessage.bold = false;
	formatMessage.size = chatboxFontSize;
	formatMessage.color = color;

	Chatline &chatline = chatlines.add( Chatline { } );
	chatline.life = 20.0;
	chatline.contents.pageWidth = chatboxWidth - 12;

	if( handle != NetworkConnectionHandle_Null )
	{
		Random random { handle };
		const u8 bitsR = 50 + random.next_u8( 205 );
		const u8 bitsG = 50 + random.next_u8( 205 );
		const u8 bitsB = 50 + random.next_u8( 205 );
		const Color colorUsername = Color { bitsR, bitsG, bitsB, 255 };

		TextFormat formatUsername;
		formatUsername.font = chatboxFont;
		formatUsername.bold = true;
		formatUsername.size = chatboxFontSize;
		formatUsername.color = colorUsername;

		TextFormat formatSpace;
		formatSpace.font = chatboxFont;
		formatSpace.size = chatboxFontSize / 2;

		const char *username = Multiplayer::usernames.contains( handle ) ?
			Multiplayer::usernames[handle].cstr : "Unknown";

		chatline.contents.append( username, formatUsername );
		chatline.contents.append( ":", formatUsername );
		chatline.contents.append( " ", formatSpace );
		chatline.contents.append( message, formatMessage );
	}
	else
	{
		chatline.contents.append( message, formatMessage );
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////