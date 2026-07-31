#pragma once

#include <manta/gfx.hpp>
#include <manta/assets.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class StaticModel
{
public:
	void init( Model model );
	void free();

	bool is_initialized() const { return vertexBuffer != nullptr; }

	void draw( float_v3 position, float_v3 scale, float_v3 rotation, Skin skin );
	void draw( float_v3 position, float_v3 scale, float_m44 matrixRotation, Skin skin );
	void draw_debug_aabb( float_v3 position, float_v3 scale, float_v3 rotation );

public:
	Model model;
	GfxVertexBuffer<GfxVertex::VertexForward> *vertexBuffer = nullptr;
	GfxIndexBuffer *indexBuffer = nullptr;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class StaticModelPosition
{
public:
	void init( Model model );
	void free();

	bool is_initialized() const { return vertexBuffer != nullptr; }

	void draw( float_v3 position, float_v3 scale, float_v3 rotation, Skin skin );
	void draw( float_v3 position, float_v3 scale, float_m44 matrixRotation, Skin skin );
	void draw_debug_aabb( float_v3 position, float_v3 scale, float_v3 rotation );

public:
	Model model;
	GfxVertexBuffer<GfxVertex::VertexPosition> *vertexBuffer = nullptr;
	GfxIndexBuffer *indexBuffer = nullptr;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////