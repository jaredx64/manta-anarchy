#pragma once

#include <core/types.hpp>

#include <types.hpp>
#include <level.hpp>
#include <multiplayer.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum_type( GameModeID, u32 )
{
	GameModeID_FreeForAll,
	GameModeID_TeamDeathmatch,
	// ...
	GAMEMODEID_COUNT,
};


constexpr const char *GAMEMODE_NAMES[GAMEMODEID_COUNT] =
{
	"Free-For-All", // GameModeID_FreeForAll
	"Team Deathmatch", // GameModeID_TeamDeathmatch
};


struct GameModeState
{
	GameModeID id = GameModeID_FreeForAll; //GameModeID_FreeForAll;
	int kills[PLAYERTEAM_COUNT] = { 0 };
	int score[PLAYERTEAM_COUNT] = { 0 };
	int time = 0;
};


struct GameModeProperties
{
	bool teams = true;
	bool respawns = true;
	int scoreLimit = 30;
	int timeLimitSeconds = 600;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct Score
{
	int kills = 0;
	int deaths = 0;
	int ping = 0;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct Killfeed
{
	NetworkConnectionHandle killer;
	NetworkConnectionHandle victim;
	double time;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace GameState
{
	extern GameModeProperties GAMEMODE_PROPERTIES[GAMEMODEID_COUNT];
	extern GameModeState gamemode;
	extern HashMap<NetworkConnectionHandle, Score> scoreboard;
	extern LevelID levelID;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace GameState
{
	extern bool init();
	extern bool free();

	extern void update_server( Delta delta );
	extern void update_client( Delta delta );

	extern void scoreboard_clear();
	extern void scoreboard_player_register( NetworkConnectionHandle handle );
	extern void scoreboard_player_release( NetworkConnectionHandle handle );
	extern void scoreboard_player_reset( NetworkConnectionHandle handle );
	extern int scoreboard_player_get_kills( NetworkConnectionHandle handle );
	extern int scoreboard_player_get_death( NetworkConnectionHandle handle );
	extern int scoreboard_player_get_ping( NetworkConnectionHandle handle );
	extern void scoreboard_player_update( NetworkConnectionHandle handle,
		int kills, int deaths, int ping );
	extern void scoreboard_draw( Delta delta );

	extern void killfeed_clear();
	extern void killfeed_add( NetworkConnectionHandle killer, NetworkConnectionHandle victim );
	extern void killfeed_draw( Delta delta );

	extern void gamemode_set( GameModeID gamemodeID );
	extern bool gamemode_has_teams();
	extern void gamemode_process_kill( NetworkConnectionHandle source, NetworkConnectionHandle target );
	extern void gamemode_update( Delta delta );

	extern void level_goto( LevelID type );

	extern void server_send_gamestate_to( NetworkConnectionHandle handle );
	extern void server_send_gamemode_to( NetworkConnectionHandle handle );
	extern void server_send_scoreboard();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////