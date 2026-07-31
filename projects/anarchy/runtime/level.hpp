#pragma once

#include <manta/gfx.hpp>
#include <manta/time.hpp>

#include <core/list.hpp>

#include <collisions.hpp>
#include <model.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum_type( LevelID, u32 )
{
	LevelID_Obscure,
	LevelID_Shipment,
	LevelID_Sunizona,

	// ...
	LEVELID_COUNT,
	LevelID_NULL = U32_MAX,
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

constexpr Model LEVEL_MODEL[LEVELID_COUNT] =
{
	Model::obscure, // LevelID_Obscure
	Model::shipment, // LevelID_Shipment
	Model::sunizona, // LevelID_Sunizona
};


constexpr Skin LEVEL_SKINS[LEVELID_COUNT] =
{
	Skin::obscure_obscure, // LevelID_Obscure
	Skin::shipment_shipment, // LevelID_Shipment
	Skin::sunizona_sunizona, // LevelID_Sunizona
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Level
{
public:
	struct Wall
	{
		float x1, y1;
		float x2, y2;
		float z1, z2;
	};

	struct Floor
	{
		float x1, y1;
		float x2, y2;
		float z1, z2;
	};

public:
	bool load( LevelID id );
	void unload();

	void draw_sky( Delta delta );
	void draw_level( Delta delta );
	void draw_mesh( Delta delta );
	void draw_normals( Delta delta );

private:
#if 0
	bool load( const char *path );
	bool load( void *data, usize size );
#endif

public:
	LevelID levelID = LevelID_NULL;
	StaticModel model;
	Collisions collision;
	GfxVertexBuffer<GfxVertex::BuiltinVertex> vertexBufferSky;
	GfxIndexBuffer indexBufferSky;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////