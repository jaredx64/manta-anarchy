#include <gamestate.hpp>

#include <core/hashmap.hpp>

#include <manta/input.hpp>
#include <manta/draw.hpp>
#include <manta/window.hpp>

#include <render.hpp>
#include <multiplayer.hpp>
#include <server.hpp>
#include <player.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

GameModeProperties GameState::GAMEMODE_PROPERTIES[GAMEMODEID_COUNT] =
{
	// GameModeID_FreeForAll
	{
		.teams = false,
		.respawns = true,
		.scoreLimit = 30,
		.timeLimitSeconds = 600,
	},
	// GameModeID_TeamDeathmatch
	{
		.teams = true,
		.respawns = true,
		.scoreLimit = 100,
		.timeLimitSeconds = 600,
	},
};

GameModeState GameState::gamemode = GameModeState { };
HashMap<NetworkConnectionHandle, Score> GameState::scoreboard;
LevelID GameState::levelID = LevelID_NULL;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static List<Killfeed> killfeed;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GameState::init()
{
	level_goto( LevelID_Sunizona );

	scoreboard.init();
	killfeed.init();

	return true;
}


bool GameState::free()
{
	killfeed.free();
	scoreboard.free();

	return true;
}


void GameState::update_server( Delta delta )
{
	if( Keyboard::check_pressed( vk_pageup ) )
	{
		levelID = levelID == LEVELID_COUNT - 1 ? 0 : levelID + 1;
		GameState::level_goto( levelID );
	}

	if( Keyboard::check_pressed( vk_pagedown ) )
	{
		levelID = levelID == 0 ? LEVELID_COUNT - 1 : levelID - 1;
		GameState::level_goto( levelID );
	}
}


void GameState::update_client( Delta delta )
{

}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GameState::scoreboard_clear()
{
	scoreboard.clear();
}


void GameState::scoreboard_player_register( NetworkConnectionHandle handle )
{
	scoreboard.add( handle, Score { } );
}


void GameState::scoreboard_player_release( NetworkConnectionHandle handle )
{
	scoreboard.remove( handle );
}


void GameState::scoreboard_player_reset( NetworkConnectionHandle handle )
{
	scoreboard.set( handle, Score { } );
}


int GameState::scoreboard_player_get_kills( NetworkConnectionHandle handle )
{
	if( !scoreboard.contains( handle ) ) { return 0; }
	return scoreboard.get( handle ).kills;
}


int GameState::scoreboard_player_get_death( NetworkConnectionHandle handle )
{
	if( !scoreboard.contains( handle ) ) { return 0; }
	return scoreboard.get( handle ).deaths;
}


int GameState::scoreboard_player_get_ping( NetworkConnectionHandle handle )
{
	if( !scoreboard.contains( handle ) ) { return 0; }
	return scoreboard.get( handle ).ping;
}


void GameState::scoreboard_player_update( NetworkConnectionHandle handle,
	int kills, int deaths, int ping )
{
	if( !scoreboard.contains( handle ) ) { return; }
	scoreboard[handle].kills = kills;
	scoreboard[handle].deaths = deaths;
	scoreboard[handle].ping = ping;
}


void GameState::scoreboard_draw( Delta delta )
{
	if( !Multiplayer::is_server() && !Keyboard::check( vk_tab ) ) { return; }

	struct ScoreCard { NetworkConnectionHandle handle; Score score; };

	static List<ScoreCard> scorecards;
	if( !scorecards.is_initialized() ) { scorecards.init(); }

	// Add Scores
	scorecards.clear();
	for( auto &s : scoreboard ) { scorecards.add( ScoreCard { s.key, s.value } ); }

	// Rank Scores
	scorecards.sort( []( const ScoreCard &left, const ScoreCard &right )
		{
			return left.score.kills > right.score.kills;
		} );

	// Draw Score Cards
	const int cardWidth = Assets::sprite( Sprite::ui_lobby_player ).width;
	const int cardHeight = Assets::sprite( Sprite::ui_lobby_player ).height;

	int scoreX = Window::width_logical() / 2 - Assets::sprite( Sprite::ui_lobby_player ).width / 2;
	int scoreY = 128;

	for( const ScoreCard &card : scorecards )
	{
		const bool isLocalPlayer = card.handle == Multiplayer::local_handle();
		const Color textColors[2] = { c_white, c_yellow };

		draw_sprite( Sprite::ui_lobby_player, isLocalPlayer ? 1 : 0, scoreX, scoreY, 1.0f, 1.0f );

		const Font font = isLocalPlayer ? fnt_iosevka.bold() : fnt_iosevka.regular();
		const int_v2 textDimensions = text_dimensions( font, 24, "Player" );


		if( Multiplayer::usernames.contains( card.handle ) )
		{
			draw_text_f( font, 24, scoreX + 136, scoreY + ( cardHeight * 0.5f ) - ( textDimensions.y * 0.5f ),
				textColors[isLocalPlayer],
				"%s", Multiplayer::usernames[card.handle].cstr );
		}
		else
		{
			draw_text_f( font, 24, scoreX + 136, scoreY + ( cardHeight * 0.5f ) - ( textDimensions.y * 0.5f ),
				textColors[isLocalPlayer],
				"%u", card.handle );
		}

		draw_text_f( font, 24, scoreX + 488, scoreY + ( cardHeight * 0.5f ) - ( textDimensions.y * 0.5f ),
			textColors[isLocalPlayer],
			"Kills: %d  Deaths: %d  Ping %d",
			card.score.kills, card.score.deaths, card.score.ping );

		if( !Players::get_player_state( card.handle ).alive )
		{
			const float skullSize = Assets::sprite( Sprite::ui_skull ).width;
			const float skullScale = static_cast<float>( textDimensions.y + 12 ) / skullSize;
			const float positionX = scoreX + 136.0f - skullSize * skullScale - 12.0f;
			const float positionY = scoreY + ( cardHeight * 0.5f ) - ( skullSize * skullScale * 0.5f );
			draw_sprite( Sprite::ui_skull, 0, positionX, positionY, skullScale, skullScale );
		}

		scoreY += Assets::sprite( Sprite::ui_lobby_player ).height + 8;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GameState::killfeed_clear()
{
	killfeed.clear();
}


void GameState::killfeed_add( NetworkConnectionHandle killer, NetworkConnectionHandle victim )
{
	killfeed.add( Killfeed { killer, victim, 10.0f } );
}


void GameState::killfeed_draw( Delta delta )
{
	for( usize i = 0; i < killfeed.count(); )
	{
		killfeed[i].time -= delta;
		if( killfeed[i].time <= 0.0 ) { killfeed.remove( i ); continue; }
		i++;
	}

	int offsetY = 0;
	for( int i = static_cast<int>( killfeed.count() - 1 ); i >= 0; i-- )
	{
		const Killfeed &entry = killfeed[i];

		const bool killerIsHostile = Players::player_is_hostile( entry.killer );
		const bool victimIsHostile = Players::player_is_hostile( entry.victim );

		const u8 alpha = static_cast<u8>( clamp( entry.time, 0.0, 1.0 ) * 255.0 );
		const Color colorHostile = Color { 255, 0, 0, alpha };
		const Color colorFriendly = Color { 50, 255, 50, alpha };
		const Color colorWhite = Color { 255, 255, 255, alpha };
		const Color colorBlack = Color { 0, 0, 0, alpha };

		const char *usernameKiller = Multiplayer::usernames.contains( entry.killer ) ?
			Multiplayer::usernames[entry.killer].cstr : "???";
		const char *usernameVictim = Multiplayer::usernames.contains( entry.victim ) ?
			Multiplayer::usernames[entry.victim].cstr : "???";

		const Font fontRegular = fnt_iosevka;
		const Font fontBold = fnt_iosevka.bold();
		const int fontSize = 24;

		const int_v2 dimensionsKiller = text_dimensions( fontBold, fontSize, usernameKiller );
		const int_v2 dimensionsVictim = text_dimensions( fontRegular, fontSize, usernameVictim );
		const int_v2 dimensionsKilled = text_dimensions( fontBold, fontSize, " killed " );

		const int x = Window::width_logical() - 64 - dimensionsVictim.x - dimensionsKilled.x - dimensionsKiller.x;
		const int y = Window::height_logical() - 64 - offsetY;

		// Killer
		draw_text( fontBold, fontSize,
			x + 1, y + 1,
			colorBlack,
			usernameKiller );
		draw_text( fontBold, fontSize,
			x, y,
			killerIsHostile ? colorHostile : colorFriendly,
			usernameKiller );

		// ... killed ...
		draw_text( fontRegular, fontSize,
			x + dimensionsKiller.x + 1, y + 1,
			colorBlack,
			" killed " );
		draw_text( fontRegular, fontSize,
			x + dimensionsKiller.x, y,
			colorWhite,
			" killed " );

		// Victim
		draw_text( fontBold, fontSize,
			x + dimensionsKiller.x + dimensionsKilled.x + 1, y + 1,
			colorBlack,
			usernameVictim );
		draw_text( fontBold, fontSize,
			x + dimensionsKiller.x + dimensionsKilled.x, y,
			victimIsHostile ? colorHostile : colorFriendly,
			usernameVictim );

		offsetY += fontSize + 8;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GameState::gamemode_set( GameModeID gamemodeID )
{
	GameState::gamemode.id = gamemodeID;

	if( Multiplayer::is_server() )
	{
		for( auto &p : Players::states ) { Server::send_gamemode_to( p.key ); }
	}
}


bool GameState::gamemode_has_teams()
{
	return GameState::GAMEMODE_PROPERTIES[GameState::gamemode.id].teams;
}


void GameState::gamemode_process_kill( NetworkConnectionHandle source, NetworkConnectionHandle target )
{
	if( source == NetworkConnectionHandle_Null ) { return; }
	Assert( Players::states.contains( source ) );
	Assert( target != NetworkConnectionHandle_Null );
	Assert( Players::states.contains( target ) );

	const PlayerTeam team = Players::player_get_team( source );
 	GameState::gamemode.kills[team] += 1;
	GameState::gamemode.score[team] += 100;
}


void GameState::gamemode_update( Delta delta )
{
	if( !Multiplayer::is_server() ) { return; }
	static GameModeState statePrevious;
	const GameModeProperties &properties = GAMEMODE_PROPERTIES[GameState::gamemode.id];

	// Only update once a second (or maybe we should update more often?)
	static Ticker updateTicker;
	if( updateTicker.tick( 1000 ) ) { GameState::gamemode.time++; }

	const bool stateDirty = memory_compare( &statePrevious, &GameState::gamemode, sizeof( GameModeState ) ) != 0;
	if( stateDirty )
	{
		if( GameState::gamemode.time >= properties.timeLimitSeconds )
		{
			// End the game...
		}

		// Send state to everyone
		for( auto &p : Players::states ) { Server::send_gamemode_to( p.key ); }
	}
	memory_copy( &statePrevious, &GameState::gamemode, sizeof( GameModeState ) );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GameState::level_goto( LevelID type )
{
	Render::level_load( type );
	levelID = type;

	if( Multiplayer::is_server() )
	{
		for( auto &p : Players::states )
		{
			Server::send_gamestate_to( p.key );
			Server::player_respawn( p.key );
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////