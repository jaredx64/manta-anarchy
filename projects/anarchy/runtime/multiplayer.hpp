#pragma once

#include <core/buffer.hpp>
#include <core/list.hpp>
#include <core/hashmap.hpp>

#include <manta/network.hpp>
#include <manta/time.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*
 * NOTE: Multiplayer code is organized such that:
 *
 * multiplayer.hpp/cpp
 *  - Contains core multiplayer systems code (packet ids, bridge between server/client)
 * server.hpp/cpp
 *  - Game specific server code
 * client.hpp/cpp
 *  - Game specific client code
 *
 * On the surface this may seem a bit convoluted, but the intent is to separate gameplay state management
 * code (for both client and server) from the core networking code.
 */

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

constexpr u32 NETWORK_VERSION = Hash::hash( PROJECT_VERSION );

constexpr int TICKS_PER_SECOND = 128;
constexpr float TICK_INTERVAL_MS = 1000.0f / TICKS_PER_SECOND;

#define USERNAME_LENGTH ( 20 )
extern char USERNAME[USERNAME_LENGTH];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum_type( PacketID_TCP, u32 )
{
	PACKETID_TCP_SYSTEM_FIRST = 0,
	PacketID_TCP_NULL = PACKETID_TCP_SYSTEM_FIRST,

	PacketID_TCP_SYSTEM_Disconnect,
	PacketID_TCP_SYSTEM_Connection_Handshake,
	PacketID_TCP_SYSTEM_Connection_Established,
	PacketID_TCP_SYSTEM_Ping,
	// ...

	PACKETID_TCP_SYSTEM_LAST,
};


enum_type( PacketID_TCP, u32 )
{
	PACKETID_TCP_FIRST = PACKETID_TCP_SYSTEM_LAST,

	PacketID_TCP_Chat = PACKETID_TCP_FIRST,
	PacketID_TCP_Usernames,
	PacketID_TCP_Connection,
	PacketID_TCP_Disconnection,
	PacketID_TCP_GameStateUpdate,
	PacketID_TCP_GameModeUpdate,
	PacketID_TCP_Scoreboard,
	PacketID_TCP_Killfeed,
	PacketID_TCP_PlayerDisconnect,
	PacketID_TCP_PlayerRespawn,
	PacketID_TCP_PlayerDamage,
	PacketID_TCP_PlayerKilled,
	PacketID_TCP_PlayerKillConfirmation,
	// ...

	PACKETID_TCP_LAST,
};


enum_type( PacketID_UDP, u32 )
{
	PACKETID_UDP_SYSTEM_FIRST = 0,
	PacketID_UDP_NULL = PACKETID_UDP_SYSTEM_FIRST,

	PacketID_UDP_SYSTEM_Connection_Handshake,

	PACKETID_UDP_SYSTEM_LAST,
};


enum_type( PacketID_UDP, u32 )
{
	PACKETID_UDP_FIRST = PACKETID_UDP_SYSTEM_LAST,

	PacketID_UDP_PlayerInput = PACKETID_UDP_FIRST,
	PacketID_UDP_PlayerState,
	PacketID_UDP_Time,
	PacketID_UDP_Gunshot,
	// ...

	PACKETID_UDP_LAST,
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum_type( ValidationState, u32 )
{
	ValidationState_Success,
	ValidationState_Fail,
	ValidationState_Corrupt,
	ValidationState_Suspicious,
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum_type( DisconnectReason, u32 )
{
	DisconnectReason_Unknown = 0,
	DisconnectReason_Connection_Unreachable,
	DisconnectReason_Handshake_Failure,
	DisconnectReason_Handshake_Version,
	DisconnectReason_Handshake_Timeout,
	DisconnectReason_Shutdown,
	DisconnectReason_Timeout,
	DisconnectReason_Suspicious,
	DisconnectReason_Kicked,
	DisconnectReason_Banned,
	// ...
	DISCONNECTREASON_COUNT,
};


extern const char *DISCONNECT_REASON_MESSAGES[DISCONNECTREASON_COUNT];

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum_type( ConnectionState, u32 )
{
	ConnectionState_NULL = 0,
	ConnectionState_Handshake_TCP,
	ConnectionState_Handshake_UDP,
	ConnectionState_Established,
	CONNECTIONSTATE_COUNT,
};


class Connection
{
public:
	NetworkConnectionHandle handle = NetworkConnectionHandle_Null;
	ConnectionState state = ConnectionState_NULL;
	Timer timerTCP = Timer { };
	Timer timerUDP = Timer { };
	Timer timerPing = Timer { };
	char username[USERNAME_LENGTH] = { '\0' };
	float ping = 0.0f;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct TimeoutEntry
{
	NetworkConnectionHandle handle;
	DisconnectReason reason;
};


class MultiplayerServer
{
public:
	void init( NetworkPort port, u32 connectionsCapacity );
	void free();
	bool connect();
	bool disconnect();
	void update( Delta delta );

	bool ban_connection( NetworkConnectionHandle handle );
	bool ban_ip( const char *ip );
	bool unban_ip( const char *ip );
	bool ip_is_banned( const char *ip );

	bool connection_disconnect( NetworkConnectionHandle handle );
	bool connection_disconnect( NetworkConnectionHandle handle, DisconnectReason reason );

	bool tcp_send_to( NetworkConnectionHandle handle, PacketID_TCP packetID, const void *data, usize size );
	bool tcp_send_to( NetworkConnectionHandle handle, PacketID_TCP packetID, const Buffer &buffer );
	bool tcp_send( PacketID_TCP packetID, const void *data, usize size );
	bool tcp_send( PacketID_TCP packetID, const Buffer &buffer );

	bool udp_send_to( NetworkConnectionHandle handle, PacketID_UDP packetID, const void *data, usize size );
	bool udp_send_to( NetworkConnectionHandle handle, PacketID_UDP packetID, const Buffer &buffer );
	bool udp_send( PacketID_UDP packetID, const void *data, usize size );
	bool udp_send( PacketID_UDP packetID, const Buffer &buffer );

private:
	u32 generate_session_key();

public:
	NetworkServerTCP tcp;
	NetworkServerUDP udp;
	HashMap<NetworkConnectionHandle, Connection> connections;
	Buffer tcpBuffer;
	Buffer udpBuffer;
	Buffer sendBuffer;

	List<NetworkIP> bans; // TODO: Temporary
	List<TimeoutEntry> timedOut;

	bool connected = false;
	static constexpr float timeoutHandshakeMS = 1000.0f;
	static constexpr float timeoutPingMS = 5000.0f;

	void ( *callbackOnConnectionEstablished )( MultiplayerServer &server, NetworkConnectionHandle handle ) = nullptr;
	void ( *callbackOnConnectionDisconnect )( MultiplayerServer &server, NetworkConnectionHandle handle ) = nullptr;

	void ( *callbackOnReceiveTCP )( MultiplayerServer &server, Connection &connection,
		PacketID_TCP packetID, Buffer &buffer ) = nullptr;
	void ( *callbackOnReceiveUDP )( MultiplayerServer &server, Connection &connection,
		PacketID_UDP packetID, Buffer &buffer ) = nullptr;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MultiplayerClient
{
public:
	void init( NetworkIP ip, NetworkPort port );
	void free();
	bool connect();
	bool disconnect();
	void update( Delta delta );

	void set_handle( NetworkConnectionHandle handle );

	bool tcp_send( PacketID_TCP packetID, const void *data, usize size );
	bool tcp_send( PacketID_TCP packetID, const Buffer &buffer );

	bool udp_send( PacketID_UDP packetID, const void *data, usize size );
	bool udp_send( PacketID_UDP packetID, const Buffer &buffer );

public:
	NetworkClientTCP tcp;
	NetworkClientUDP udp;
	NetworkConnectionHandle handle = NetworkConnectionHandle_Null;
	ConnectionState connectionState = ConnectionState_NULL;
	DisconnectReason disconnectReason = DisconnectReason_Unknown;
	Buffer tcpBuffer;
	Buffer udpBuffer;
	Buffer sendBuffer;

	bool connected = false;
	bool disconnectPending = false;
	float ping = 0.0f;

	Timer timeConnected = Timer { };
	Timer timerTCP = Timer { };
	Timer timerUDP = Timer { };
	static constexpr float timeoutMS = 10000.0f;

	void ( *callbackOnDisconnect )( MultiplayerClient &client ) = nullptr;
	void ( *callbackOnReceiveTCP )( MultiplayerClient &client, PacketID_TCP packetID, Buffer &buffer ) = nullptr;
	void ( *callbackOnReceiveUDP )( MultiplayerClient &client, PacketID_UDP packetID, Buffer &buffer ) = nullptr;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum_type( MultiplayerState, int )
{
	MultiplayerState_Null,
	MultiplayerState_Client,
	MultiplayerState_Server,
};


namespace Multiplayer
{
	extern MultiplayerState state;
	extern MultiplayerServer server;
	extern MultiplayerClient client;

	extern NetworkIP hostIP;
	extern NetworkPort hostPort;

	struct Username { char cstr[USERNAME_LENGTH] = { '\0' }; };
	extern HashMap<NetworkConnectionHandle, Username> usernames;

	extern bool init();
	extern bool free();

	extern void update( Delta delta );
	extern void update_debug( Delta delta );

	extern void draw( Delta delta );
	extern void draw_debug( Delta delta );

	extern bool is_server();
	extern bool is_client();
	extern bool is_disconnected();

	extern void local_username_validate();
	extern NetworkConnectionHandle local_handle();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
