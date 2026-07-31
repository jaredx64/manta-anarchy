#include <multiplayer.hpp>

#include <core/string.hpp>

#include <manta/console.hpp>
#include <manta/time.hpp>

#include <client.hpp>
#include <server.hpp>
#include <menu.hpp>
#include <gamestate.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// TEMPORARY STUFF
#include <player.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char USERNAME[USERNAME_LENGTH] = "";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *DISCONNECT_REASON_MESSAGES[DISCONNECTREASON_COUNT] =
{
	"Server Shutdown", // DisconnectReason_Unknown
	"Unable to establish connection. Server offline.", // DisconnectReason_Connection_Unreachable
	"Failed to establish connection.", // DisconnectReason_Handshake_Failure
	"Game version does not match the server!", // DisconnectReason_Handshake_Version
	"Failed to establish connection.", // DisconnectReason_Handshake_Timeout
	"Server Shutdown", // DisconnectReason_Shutdown
	"Connection Timeout", // DisconnectReason_Timeout
	"Suspicious Behavior", // DisconnectReason_Suspicious
	"Kicked by Server", // DisconnectReason_Kicked
	"Banned from Server", // DisconnectReason_Banned
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MultiplayerState Multiplayer::state = MultiplayerState_Null;
MultiplayerServer Multiplayer::server;
MultiplayerClient Multiplayer::client;

NetworkIP Multiplayer::hostIP = "127.0.0.1";
NetworkPort Multiplayer::hostPort = NETWORK_PORT_DEFAULT;

HashMap<NetworkConnectionHandle, Multiplayer::Username> Multiplayer::usernames;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static CommandHandle CMD_HOST;
static CommandHandle CMD_CONNECT;
static CommandHandle CMD_DISCONNECT;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool validate_username_string( const char *buffer, usize length )
{
	bool foundNull = false;
	int lastCharIndex = -1;

	for( usize i = 0; i < length; i++ )
	{
		unsigned char c = static_cast<unsigned char>( buffer[i] );

		if( !foundNull )
		{
			if( c == '\0' )
			{
				foundNull = true;
				continue;
			}

			if( c < 32 || c > 126 ) { return false; } // Printable ASCII
			if( i == 0 && c == ' ' ) { return false; } // Cannot start with whitespace

			lastCharIndex = static_cast<int>( i );
		}
		else
		{
			if( c != 0 ) { return false; } // Everything after '\0' must be zero
		}
	}

	if( !foundNull ) { return false; } // Must be null terminated
	if( lastCharIndex < 2 ) { return false; } // Must be at least 3 chars
	if( lastCharIndex >= 0 && buffer[lastCharIndex] == ' ' ) { return false; } // Cannot end with whitespace

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void server_process_connection( void *context, NetworkConnectionHandle handle )
{
	Assert( context != nullptr );
	MultiplayerServer *server = reinterpret_cast<MultiplayerServer *>( context );

	Connection connection;
	connection.handle = handle;
	connection.state = ConnectionState_Handshake_TCP;
	connection.timerTCP.start();

	const bool success = server->connections.add( handle, static_cast<Connection &&>( connection ) );
	Assert( success ); // Note: This should never fail so if it does, something is wrong!
}


static void server_process_disconnect( void *context, NetworkConnectionHandle handle )
{
	Assert( context != nullptr );
	MultiplayerServer *server = reinterpret_cast<MultiplayerServer *>( context );

	server->udp.connection_release( handle );

	if( !server->connections.remove( handle ) ) { return; }

	if( server->callbackOnConnectionDisconnect ) { server->callbackOnConnectionDisconnect( *server, handle ); }
}


static void server_tcp_process_packet( void *context, NetworkConnectionHandle handle, Buffer &receiveBuffer )
{
	Assert( context != nullptr );
	MultiplayerServer *server = reinterpret_cast<MultiplayerServer *>( context );

	Buffer &sendBuffer = server->sendBuffer;
	if( !server->connections.contains( handle ) ) { return; }
	Connection &connection = server->connections.get( handle );
	connection.timerTCP.start();

	PacketID_TCP packetID;
	if( !receiveBuffer.try_read<PacketID_TCP>( packetID ) ) { return; }

	switch( packetID )
	{
		case PacketID_TCP_NULL: return;

		case PacketID_TCP_SYSTEM_Disconnect:
		{
			PrintLn( "Connection %u Disconnected", handle );
			server->connection_disconnect( handle );
		}
		return;

		case PacketID_TCP_SYSTEM_Connection_Handshake:
		{
			if( connection.state != ConnectionState_Handshake_TCP ) { return; }
			connection.state = ConnectionState_Handshake_UDP;

			// 1. Version
			u32 version;
			if( !receiveBuffer.try_read<u32>( version ) )
			{
				server->connection_disconnect( handle, DisconnectReason_Handshake_Failure );
				return;
			}
			if( version != NETWORK_VERSION )
			{
				server->connection_disconnect( handle, DisconnectReason_Handshake_Version );
				return;
			}

			// 2. User ID
			u32 userID;
			if( !receiveBuffer.try_read<u32>( userID ) ) // TODO
			{
				server->connection_disconnect( handle, DisconnectReason_Handshake_Failure );
				return;
			}

			// Username
			if( !receiveBuffer.try_read_bytes( connection.username, USERNAME_LENGTH ) ||
				!validate_username_string( connection.username, USERNAME_LENGTH ) )
			{
				server->connection_disconnect( handle, DisconnectReason_Handshake_Failure );
				return;
			}
			connection.username[USERNAME_LENGTH - 1] = '\0';

			// TODO: 3. User ID Verification
			//char buffer[256];
			//userID.to_string( buffer, sizeof( buffer ) );
			//PrintLn( "Client connection handshake! HANDLE: %u, USER ID: %s", handle, buffer );

			server->udp.connection_register( handle );

			sendBuffer.clear();
			sendBuffer.write<NetworkConnectionHandle>( handle );
			server->tcp_send_to( handle, PacketID_TCP_SYSTEM_Connection_Handshake, sendBuffer );
		}
		return;

		case PacketID_TCP_SYSTEM_Ping:
		{
			if( connection.state != ConnectionState_Established ) { return; }
			connection.ping = static_cast<float>( connection.timerPing.ms() );
		};
		return;

		default:
		{
			if( connection.state != ConnectionState_Established ) { return; }
			if( !server->callbackOnReceiveTCP ) { return; }
			server->callbackOnReceiveTCP( *server, connection, packetID, receiveBuffer );
		}
		return;
	};
};


static void server_udp_process_packet( void *context, NetworkConnectionHandle handle, Buffer &receiveBuffer )
{
	Assert( context != nullptr );
	MultiplayerServer *server = reinterpret_cast<MultiplayerServer *>( context );

	Buffer &sendBuffer = server->sendBuffer;
	if( !server->connections.contains( handle ) ) { return; }
	Connection &connection = server->connections.get( handle );
	connection.timerUDP.start();

	PacketID_UDP packetID;
	if( !receiveBuffer.try_read<PacketID_UDP>( packetID ) ) { return; }

	switch( packetID )
	{
		case PacketID_UDP_NULL: return;

		case PacketID_UDP_SYSTEM_Connection_Handshake:
		{
			if( connection.state != ConnectionState_Handshake_UDP ) { return; }

			// Ban Check
			const u32 connectionIndex = server->udp.connection_get_index( handle );
			if( connectionIndex == U32_MAX )
			{
				server->connection_disconnect( handle, DisconnectReason_Handshake_Failure );
				return;
			}
			const char *ip = server->udp.connections[connectionIndex].endpoint.ip.cstr();
			if( server->ip_is_banned( ip ) )
			{
				server->connection_disconnect( handle, DisconnectReason_Banned );
				PrintLn( PrintColor_Red, "Connection Handshake Failed - IP Banned: %s (%s, %u)",
					ip, connection.username, handle );
				return;
			}

			// Success
			connection.state = ConnectionState_Established;

			PrintLn( "Connection handshake established! (%u)", handle );
			connection.timerPing.start();

			sendBuffer.clear();
			server->tcp_send_to( handle, PacketID_TCP_SYSTEM_Connection_Established, sendBuffer );

			if( server->callbackOnConnectionEstablished )
			{
				server->callbackOnConnectionEstablished( *server, connection.handle );
			}
		}
		return;

		default:
		{
			if( connection.state != ConnectionState_Established ) { return; }
			if( !server->callbackOnReceiveUDP ) { return; }
			server->callbackOnReceiveUDP( *server, connection, packetID, receiveBuffer );
		}
		return;
	};
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void client_send_handshake_tcp( void *context )
{
	Assert( context != nullptr );
	MultiplayerClient *client = reinterpret_cast<MultiplayerClient *>( context );
	Buffer &sendBuffer = client->sendBuffer;

	sendBuffer.clear();
	sendBuffer.write<u32>( NETWORK_VERSION ); // Version
	sendBuffer.write<u32>( 0U ); // TODO: User ID authentication
	sendBuffer.write( USERNAME, USERNAME_LENGTH );
	client->tcp_send( PacketID_TCP_SYSTEM_Connection_Handshake, sendBuffer );
};


static void client_send_handshake_udp( void *context )
{
	Assert( context != nullptr );
	MultiplayerClient *client = reinterpret_cast<MultiplayerClient *>( context );
	Buffer &sendBuffer = client->sendBuffer;

	//PrintLn( "Send UDP handshake! %u", client->handle );

	sendBuffer.clear();
	client->udp_send( PacketID_UDP_SYSTEM_Connection_Handshake, sendBuffer );
};


static void client_process_connection( void *context )
{
	Assert( context != nullptr );
	MultiplayerClient *client = reinterpret_cast<MultiplayerClient *>( context );

	client->connectionState = ConnectionState_Handshake_TCP;

	client_send_handshake_tcp( context );
}


static void client_process_disconnect( void *context )
{
	Assert( context != nullptr );
	MultiplayerClient *client = reinterpret_cast<MultiplayerClient *>( context );
	client->disconnectPending = true;
}


static void client_tcp_process_packet( void *context, NetworkConnectionHandle handle, Buffer &receiveBuffer )
{
	Assert( context != nullptr );
	MultiplayerClient *client = reinterpret_cast<MultiplayerClient *>( context );
	Buffer &sendBuffer = client->sendBuffer;
	client->timerTCP.start();

	PacketID_TCP packetID;
	if( !receiveBuffer.try_read<PacketID_TCP>( packetID ) ) { return; }

	switch( packetID )
	{
		case PacketID_TCP_NULL: return;

		case PacketID_TCP_SYSTEM_Disconnect:
		{
			DisconnectReason reason;
			if( !receiveBuffer.try_read<DisconnectReason>( reason ) ) { return; }
			client->disconnectReason = reason < DISCONNECTREASON_COUNT ? reason : DisconnectReason_Unknown;
		}
		return;

		case PacketID_TCP_SYSTEM_Connection_Handshake:
		{
			if( client->connectionState != ConnectionState_Handshake_TCP ) { return; }

			NetworkConnectionHandle handleAssigned;
			if( !receiveBuffer.try_read<NetworkConnectionHandle>( handleAssigned ) ) { return; }
			if( handleAssigned == NetworkConnectionHandle_Null ) { return; }

			client->connectionState = ConnectionState_Handshake_UDP;
			client->set_handle( handleAssigned );
			PrintLn( "TCP: Connection handshake! HANDLE: %u", client->handle );

			client_send_handshake_udp( context );
		}
		return;

		case PacketID_TCP_SYSTEM_Connection_Established:
		{
			if( client->connectionState != ConnectionState_Handshake_UDP ) { return; }
			client->connectionState = ConnectionState_Established;

			client->timeConnected.start();
			PrintLn( "TCP: Connection established! HANDLE: %u", client->handle );
		}
		return;

		case PacketID_TCP_SYSTEM_Ping:
		{
			float ping;
			if( !receiveBuffer.try_read<float>( ping ) ) { return; }
			client->ping = ping;

			sendBuffer.clear();
			client->tcp_send( PacketID_TCP_SYSTEM_Ping, sendBuffer );
		};
		return;

		default:
		{
			if( !client->callbackOnReceiveTCP ) { return; }
			client->callbackOnReceiveTCP( *client, packetID, receiveBuffer );
		}
		return;
	};
};


static void client_udp_process_packet( void *context, NetworkConnectionHandle handle, Buffer &receiveBuffer )
{
	Assert( context != nullptr );
	MultiplayerClient *client = reinterpret_cast<MultiplayerClient *>( context );
	Buffer &sendBuffer = client->sendBuffer;
	client->timerUDP.start();

	PacketID_UDP packetID;
	if( !receiveBuffer.try_read<PacketID_UDP>( packetID ) ) { return; }

	switch( packetID )
	{
		case PacketID_UDP_NULL: return;

		default:
		{
			if( !client->callbackOnReceiveUDP ) { return; }
			client->callbackOnReceiveUDP( *client, packetID, receiveBuffer );
		}
		return;
	};
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void MultiplayerServer::init( NetworkPort port, u32 connectionsCapacity )
{
	tcp.init( port, connectionsCapacity, this );
	udp.init( port, connectionsCapacity, this );
	connections.init( connectionsCapacity * 2, Connection { } );
	bans.init();
	timedOut.init();
	tcpBuffer.init();
	udpBuffer.init();
	sendBuffer.init();
}


void MultiplayerServer::free()
{
	sendBuffer.free();
	udpBuffer.free();
	tcpBuffer.free();
	timedOut.free();
	bans.free();
	connections.free();
	udp.free();
	tcp.free();
}


bool MultiplayerServer::connect()
{
	Assert( !connected );

	if( !udp.connect() )
	{
		PrintLn( "UDP failed!" );
		return false;
	}

	if( !tcp.connect() )
	{
		PrintLn( "TCP failed!" );
		ErrorIf( !udp.disconnect(), "%s: failed to shutdown UDP on failed TCP connect", __FUNCTION__ );
		return false;
	}

	PrintLn( "Connection successful!" );

	connected = true;
	return true;
}


bool MultiplayerServer::disconnect()
{
	Assert( connected );

	// TODO: Graceful disconnect of connections

	ErrorIf( !udp.disconnect(), "%s: failed to shutdown UDP", __FUNCTION__ );
	ErrorIf( !tcp.disconnect(), "%s: failed to shutdown TCP", __FUNCTION__ );

	connections.clear();
	timedOut.clear();
	tcpBuffer.clear();
	udpBuffer.clear();
	sendBuffer.clear();

	connected = false;
	return true;
}


void MultiplayerServer::update( Delta delta )
{
	Assert( connected );

	// Connections
	const NetworkConnectionHandle newConnectionHandle = tcp.connection_accept( server_process_connection );
	if( newConnectionHandle != NetworkConnectionHandle_Null )
	{
		PrintLn( "New incoming connection... (%u)", newConnectionHandle );
	}

	// Packets
	udp.receive( server_udp_process_packet );
	tcp.receive( server_tcp_process_packet, server_process_disconnect );

	// Ping & Timeouts
	timedOut.clear();
	for( auto &connectionKV : connections )
	{
		Connection &connection = connectionKV.value;

		if( connection.state == ConnectionState_Established )
		{
			if( connection.timerTCP.ms() >= timeoutPingMS )
			{
				const char *username = Multiplayer::usernames.contains( connection.handle ) ?
					Multiplayer::usernames[connection.handle].cstr : "n/a";
				PrintLn( "Connection Timeout! (%s, %u)", username, connection.handle );
				timedOut.add( TimeoutEntry { connection.handle, DisconnectReason_Timeout } );
				continue;
			}
		}
		else
		{
			if( connection.timerTCP.ms() > timeoutHandshakeMS )
			{
				PrintLn( "Connection Handshake Timeout! (%u)", connection.handle );
				timedOut.add( TimeoutEntry { connection.handle, DisconnectReason_Handshake_Timeout } );
				continue;
			}
		}

		if( Frame::tickSecond && connection.state == ConnectionState_Established )
		{
			sendBuffer.clear();
			sendBuffer.write<float>( connection.ping );
			tcp_send_to( connection.handle, PacketID_TCP_SYSTEM_Ping, sendBuffer );
			connection.timerPing.start();
		}
	}

	for( const TimeoutEntry &entry : timedOut ) { connection_disconnect( entry.handle, entry.reason ); }
}


bool MultiplayerServer::ban_connection( NetworkConnectionHandle handle )
{
	if( !connections.contains( handle ) ) { return false; }
	const u32 connectionIndex = udp.connection_get_index( handle );
	if( connectionIndex == U32_MAX ) { return false; }
	const char *ip = udp.connections[connectionIndex].endpoint.ip.cstr();
	if( !ip || ip[0] == '\0' ) { return false; }
	bans.add( ip );
	connection_disconnect( handle, DisconnectReason_Banned );
	return true;
}


bool MultiplayerServer::ban_ip( const char *ip )
{
	if( !ip || ip[0] == '\0' ) { return false; }
	bans.add( ip );
	return true;
}


bool MultiplayerServer::unban_ip( const char *ip )
{
	if( !ip || ip[0] == '\0' ) { return false; }

	bool unbanned = false;
	for( usize i = 0; i < bans.count(); )
	{
		if( streq_case_insensitive( ip, bans[i].cstr() ) ) { bans.remove( i ); unbanned = true; continue; }
		i++;
	}
	return unbanned;
}


bool MultiplayerServer::ip_is_banned( const char *ip )
{
	if( !ip || ip[0] == '\0' ) { return false; }

	for( usize i = 0; i < bans.count(); i++ )
	{
		if( streq_case_insensitive( ip, bans[i].cstr() ) ) { return true; }
	}

	return false;
}


bool MultiplayerServer::connection_disconnect( NetworkConnectionHandle handle )
{
	if( handle == NetworkConnectionHandle_Null ) { return false; }
	if( !connections.contains( handle ) ) { return false; }
	tcp.connection_disconnect( handle, server_process_disconnect );
	return true;
};


bool MultiplayerServer::connection_disconnect( NetworkConnectionHandle handle, DisconnectReason reason )
{
	if( handle == NetworkConnectionHandle_Null ) { return false; }
	if( !connections.contains( handle ) ) { return false; }

	sendBuffer.clear();
	sendBuffer.write<DisconnectReason>( reason );
	tcp_send_to( handle, PacketID_TCP_SYSTEM_Disconnect, sendBuffer );
	return connection_disconnect( handle );
}


bool MultiplayerServer::tcp_send_to( NetworkConnectionHandle handle, PacketID_TCP packetID, const void *data, usize size )
{
	tcpBuffer.clear();
	tcpBuffer.write<PacketID_TCP>( packetID );
	tcpBuffer.write( data, size );
	return tcp.send_to( handle, tcpBuffer.data, tcpBuffer.size() );
}


bool MultiplayerServer::tcp_send_to( NetworkConnectionHandle handle, PacketID_TCP packetID, const Buffer &buffer )
{
	return MultiplayerServer::tcp_send_to( handle, packetID, buffer.data, buffer.size() );
}


bool MultiplayerServer::tcp_send( PacketID_TCP packetID, const void *data, usize size )
{
	tcpBuffer.clear();
	tcpBuffer.write<PacketID_TCP>( packetID );
	tcpBuffer.write( data, size );
	return tcp.send( tcpBuffer.data, tcpBuffer.size() );
}


bool MultiplayerServer::tcp_send( PacketID_TCP packetID, const Buffer &buffer )
{
	return MultiplayerServer::tcp_send( packetID, buffer.data, buffer.size() );
}


bool MultiplayerServer::udp_send_to( NetworkConnectionHandle handle, PacketID_UDP packetID, const void *data, usize size )
{
	udpBuffer.clear();
	udpBuffer.write<PacketID_UDP>( packetID );
	udpBuffer.write( data, size );
	return udp.send_to( handle, udpBuffer.data, udpBuffer.size() );
}


bool MultiplayerServer::udp_send_to( NetworkConnectionHandle handle, PacketID_UDP packetID, const Buffer &buffer )
{
	return MultiplayerServer::udp_send_to( handle, packetID, buffer.data, buffer.size() );
}


bool MultiplayerServer::udp_send( PacketID_UDP packetID, const void *data, usize size )
{
	udpBuffer.clear();
	udpBuffer.write<PacketID_UDP>( packetID );
	udpBuffer.write( data, size );
	return udp.send( udpBuffer.data, udpBuffer.size() );
}


bool MultiplayerServer::udp_send( PacketID_UDP packetID, const Buffer &buffer )
{
	return MultiplayerServer::udp_send( packetID, buffer.data, buffer.size() );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void MultiplayerClient::init( NetworkIP ip, NetworkPort port )
{
	tcp.init( ip, port, this );
	udp.init( ip, port, this );
	tcpBuffer.init();
	udpBuffer.init();
	sendBuffer.init();
}


void MultiplayerClient::free()
{
	sendBuffer.free();
	udpBuffer.free();
	tcpBuffer.free();
	udp.free();
	tcp.free();
}


bool MultiplayerClient::connect()
{
	Assert( !connected );

	Multiplayer::local_username_validate(); // TODO: Temporary?

	set_handle( NetworkConnectionHandle_Null );
	this->connectionState = ConnectionState_NULL;
	this->disconnectReason = DisconnectReason_Unknown;
	this->disconnectPending = false;
	this->ping = 0.0f;

	timerTCP.start();
	timerUDP.start();
	timeConnected.start();

	if( !udp.connect() )
	{
		PrintLn( "UDP failed!" );
		return false;
	}

	if( !tcp.connect( client_process_connection ) )
	{
		PrintLn( "TCP failed!" );
		ErrorIf( !udp.disconnect(), "%s: failed to shutdown UDP on failed TCP connect", __FUNCTION__ );
		return false;
	}

	PrintLn( "Connection successful!" );
	connected = true;
	return true;
}


bool MultiplayerClient::disconnect()
{
	Assert( connected );

	// TODO: Graceful disconnect of connections

	ErrorIf( !udp.disconnect(), "%s: failed to shutdown UDP", __FUNCTION__ );
	ErrorIf( !tcp.disconnect( client_process_disconnect ), "%s: failed to shutdown TCP", __FUNCTION__ );

	set_handle( NetworkConnectionHandle_Null );
	this->connectionState = ConnectionState_NULL;
	this->disconnectPending = false;

	tcpBuffer.clear();
	udpBuffer.clear();
	sendBuffer.clear();

	connected = false;
	return true;
}


void MultiplayerClient::update( Delta delta )
{
	Assert( connected );

	// UDP Handshake
	if( connectionState == ConnectionState_Handshake_UDP ) { client_send_handshake_udp( this ); }

	// Packets
	udp.receive( client_udp_process_packet );
	tcp.receive( client_tcp_process_packet, client_process_disconnect );

	// Timeouts
	if( timerTCP.ms() >= timeoutMS )
	{
		if( disconnectReason == DisconnectReason_Unknown ) { disconnectReason = DisconnectReason_Timeout; }
		disconnectPending = true;
	}

	// Deferred teardown: the callback frees this client, so nothing may touch it afterwards
	if( disconnectPending )
	{
		disconnectPending = false;
		if( callbackOnDisconnect ) { callbackOnDisconnect( *this ); }
	}
}


void MultiplayerClient::set_handle( NetworkConnectionHandle handle )
{
	this->handle = handle;
	udp.set_handle( handle );
}


bool MultiplayerClient::tcp_send( PacketID_TCP packetID, const void *data, usize size )
{
	tcpBuffer.clear();
	tcpBuffer.write<PacketID_TCP>( packetID );
	tcpBuffer.write( data, size );
	return tcp.send( tcpBuffer.data, tcpBuffer.size() );
}


bool MultiplayerClient::tcp_send( PacketID_TCP packetID, const Buffer &buffer )
{
	return MultiplayerClient::tcp_send( packetID, buffer.data, buffer.size() );
}


bool MultiplayerClient::udp_send( PacketID_UDP packetID, const void *data, usize size )
{
	udpBuffer.clear();
	udpBuffer.write<PacketID_UDP>( packetID );
	udpBuffer.write( data, size );
	return udp.send( udpBuffer.data, udpBuffer.size() );
}


bool MultiplayerClient::udp_send( PacketID_UDP packetID, const Buffer &buffer )
{
	return MultiplayerClient::udp_send( packetID, buffer.data, buffer.size() );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Multiplayer::init()
{
	usernames.init();

	CMD_HOST = Console::command_init( "host <port>", "Host a session", CONSOLE_COMMAND_LAMBDA
		{
			Multiplayer::hostPort = Console::get_parameter_u32( 0, NETWORK_PORT_DEFAULT );
			Console::command_execute( "disconnect" );
			if( Multiplayer::hostPort > 65535 )
			{
				Console::Log( c_red, "Server post must be between 0 - 65535" );
				Multiplayer::hostPort = NETWORK_PORT_DEFAULT;
				return;
			}

			if( Server::init() )
			{
				Console::Log( c_lime, "Started hosting server on port %u", Multiplayer::hostPort );
				Console::close();
				Menu::state_goto( MenuState_None );
				Menu::clear_state_history();
			}
			else
			{
				Console::Log( c_red, "Failed to host server on port %u", Multiplayer::hostPort );
			}
		} );

	CMD_CONNECT = Console::command_init( "connect <ip:port>", "Connect to a specific IP & Port", CONSOLE_COMMAND_LAMBDA
		{
			const char *ipPort = Console::get_parameter_string( 0, "127.0.0.1:25565" );
			Console::command_execute( "disconnect" );
			if( Network::parse_ip_port( ipPort, Multiplayer::hostIP, Multiplayer::hostPort ) )
			{
				if( Client::init() )
				{
					Console::Log( c_lime, "Connected to: %s:%u", Multiplayer::hostIP.cstr(), Multiplayer::hostPort );
					Console::close();
					Menu::state_goto( MenuState_None );
					Menu::clear_state_history();
				}
				else
				{
					Console::Log( c_red, "Failed to connect to: %s:%u", Multiplayer::hostIP.cstr(), Multiplayer::hostPort );
					Menu::state_goto( MenuState_Error );
					Menu::clear_state_history();
					Multiplayer::client.disconnectReason = DisconnectReason_Connection_Unreachable;
				}
			}
			else
			{
				Multiplayer::hostIP = "127.0.0.1";
				Multiplayer::hostPort = NETWORK_PORT_DEFAULT;
				Console::Log( c_red, "Unable to parse iP & port from '%s'", ipPort );
			}
		} );

	CMD_DISCONNECT = Console::command_init( "disconnect", "Disconnect the current session", CONSOLE_COMMAND_LAMBDA
		{
			GameState::scoreboard_clear();
			GameState::killfeed_clear();

			if( Multiplayer::is_server() )
			{
				Server::free();
				Players::states.clear();
				Players::positions.clear();
				Menu::state_goto( MenuState_Main );
				Menu::clear_state_history();
			}
			else if( Multiplayer::is_client() )
			{
				Client::free();
				Players::states.clear();
				Players::positions.clear();
				Menu::state_goto( MenuState_Main );
				Menu::clear_state_history();
			}
		} );

	return true;
}


bool Multiplayer::free()
{
	Console::command_free( CMD_DISCONNECT );
	Console::command_free( CMD_CONNECT );
	Console::command_free( CMD_HOST );
	usernames.free();
	return true;
}


void Multiplayer::update( Delta delta )
{
	if( Multiplayer::is_client() ) { Client::update( delta ); }
	if( Multiplayer::is_server() ) { Server::update( delta ); }
}


void Multiplayer::draw( Delta delta )
{
	if( Multiplayer::is_client() ) { Client::draw( delta ); }
	if( Multiplayer::is_server() ) { Server::draw( delta ); }
}


void Multiplayer::draw_debug( Delta delta )
{
	if( Multiplayer::is_client() ) { Client::draw_debug( delta ); }
	if( Multiplayer::is_server() ) { Server::draw_debug( delta ); }
}


bool Multiplayer::is_server()
{
	return Multiplayer::state == MultiplayerState_Server;
}


bool Multiplayer::is_client()
{
	return Multiplayer::state == MultiplayerState_Client;
}


bool Multiplayer::is_disconnected()
{
	return Multiplayer::state == MultiplayerState_Null;
}


NetworkConnectionHandle Multiplayer::local_handle()
{
	if( Multiplayer::is_client() ) { return client.handle; }
	return NetworkConnectionHandle_Null;
}


void Multiplayer::local_username_validate()
{
	static String string;

	string = Menu::inputMainUsernameContents;
	string.trim();

	if( string.length_codepoints() < 3 )
	{
		string = "Player";
		string.append( static_cast<u16>( Time::seed() ) );
	}

	memory_set( Menu::inputMainUsernameContents, 0, sizeof( Menu::inputMainUsernameContents ) );
	snprintf( Menu::inputMainUsernameContents, sizeof( Menu::inputMainUsernameContents ), "%s", string.cstr() );
	memory_set( USERNAME, 0, sizeof( USERNAME ) );
	snprintf( USERNAME, sizeof( USERNAME ), "%s", string.cstr() );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
