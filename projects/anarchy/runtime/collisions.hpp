#pragma once

#include <core/list.hpp>
#include <core/math.hpp>

#include <manta/gfx.hpp>
#include <manta/3d.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Partition
{
public:
	void init( float_v3 xyzMin, float_v3 xyzMax );
	void free();

public:
	float_v3 xyzMin;
	float_v3 xyzMax;
	List<float_v3> vertices;
};


class Collisions
{
public:
	void init();
	void free();

	void init_paritions();
	void free_paritions();

	usize get_partition_index( usize partitionX, usize partitionY, usize partitionZ );
	usize get_partition_index( float_v3 position );

	bool raycast( const float_r3 &ray, float_r3::hit &hit );
	bool raycast_partitions( const float_r3 &ray, float_r3::hit &hit );

	bool aabb_sweep( const float_v3 &aabbMin, const float_v3 &aabbMax,
		const float_v3 &position, const float_v3 &delta, AABBSweepHitFloat &hit );
	bool aabb_sweep_partitions( const float_v3 &aabbMin, const float_v3 &aabbMax,
		const float_v3 &position, const float_v3 &delta, AABBSweepHitFloat &hit );

	void draw_debug( Delta delta );

public:
	List<float_v3> vertices;

	const float PARTIION_SIZE = 96.0f;

	float_v3 partitionsXYZMin;
	float_v3 partitionsXYZMax;
	usize partitionsX = 0;
	usize partitionsY = 0;
	usize partitionsZ = 0;
	usize partitionsCount = 0;
	Partition *partitions = nullptr;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////