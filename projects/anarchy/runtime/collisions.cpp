#include <collisions.hpp>

#include <manta/3d.hpp>
#include <manta/random.hpp>

#include <render.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Partition::init( float_v3 xyzMin, float_v3 xyzMax )
{
	this->xyzMin = xyzMin;
	this->xyzMax = xyzMax;
	vertices.init();
}


void Partition::free()
{
	vertices.free();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Collisions::init()
{
	vertices.init();
}


void Collisions::free()
{
	vertices.free();
}


usize Collisions::get_partition_index( usize partitionX, usize partitionY, usize partitionZ )
{
	return partitionX + partitionY * partitionsX + partitionZ * partitionsY * partitionsX;
}


usize Collisions::get_partition_index( float_v3 position )
{
	const usize partitionX = static_cast<usize>(
		( clamp( position.x, partitionsXYZMin.x, partitionsXYZMax.x ) - partitionsXYZMin.x ) / PARTIION_SIZE );
	const usize partitionY = static_cast<usize>(
		( clamp( position.y, partitionsXYZMin.y, partitionsXYZMax.y ) - partitionsXYZMin.y ) / PARTIION_SIZE );
	const usize partitionZ = static_cast<usize>(
		( clamp( position.z, partitionsXYZMin.z, partitionsXYZMax.z ) - partitionsXYZMin.z ) / PARTIION_SIZE );

	return partitionX + partitionY * partitionsX + partitionZ * partitionsY * partitionsX;
}


void Collisions::init_paritions()
{
	// NOTE: Assumption is that the "vertices" List is already filled
	partitionsXYZMin = float_v3 { FLOAT_MAX, FLOAT_MAX, FLOAT_MAX };
	partitionsXYZMax = float_v3 { FLOAT_MIN, FLOAT_MIN, FLOAT_MIN };

	for( float_v3 &vertex : vertices )
	{
		partitionsXYZMin.x = min( vertex.x, partitionsXYZMin.x );
		partitionsXYZMin.y = min( vertex.y, partitionsXYZMin.y );
		partitionsXYZMin.z = min( vertex.z, partitionsXYZMin.z );
		partitionsXYZMax.x = max( vertex.x, partitionsXYZMax.x );
		partitionsXYZMax.y = max( vertex.y, partitionsXYZMax.y );
		partitionsXYZMax.z = max( vertex.z, partitionsXYZMax.z );
	}
	partitionsXYZMin -= float_v3 { 1.0f, 1.0f, 1.0f };
	partitionsXYZMax += float_v3 { 1.0f, 1.0f, 1.0f };

	partitionsX = static_cast<usize>( ceilf( ( partitionsXYZMax.x - partitionsXYZMin.x ) / PARTIION_SIZE ) );
	partitionsY = static_cast<usize>( ceilf( ( partitionsXYZMax.y - partitionsXYZMin.y ) / PARTIION_SIZE ) );
	partitionsZ = static_cast<usize>( ceilf( ( partitionsXYZMax.z - partitionsXYZMin.z ) / PARTIION_SIZE ) );
	partitionsCount = partitionsX * partitionsY * partitionsZ;

	MemoryAssert( partitions == nullptr );
	partitions = reinterpret_cast<Partition *>( memory_alloc( partitionsCount * sizeof( Partition ) ) );

	for( usize z = 0; z < partitionsZ; z++ )
	for( usize y = 0; y < partitionsY; y++ )
	for( usize x = 0; x < partitionsX; x++ )
	{
		const usize index = get_partition_index( x, y, z );
		new ( &partitions[index] ) Partition();

		const float_v3 xyzMin = float_v3
		{
			partitionsXYZMin.x + x * PARTIION_SIZE,
			partitionsXYZMin.y + y * PARTIION_SIZE,
			partitionsXYZMin.z + z * PARTIION_SIZE,
		};

		const float_v3 xyzMax = float_v3
		{
			xyzMin.x + PARTIION_SIZE,
			xyzMin.y + PARTIION_SIZE,
			xyzMin.z + PARTIION_SIZE,
		};

		partitions[index].init( xyzMin, xyzMax );
	}

	Assert( vertices.count() % 3 == 0 );
	for( usize i = 0; i < vertices.count(); i += 3 )
	{
		const float_v3 &v0 = vertices[i + 0];
		const float_v3 &v1 = vertices[i + 1];
		const float_v3 &v2 = vertices[i + 2];

		const usize partitionIndex0 = get_partition_index( v0 );
		const usize partitionIndex1 = get_partition_index( v1 );
		const usize partitionIndex2 = get_partition_index( v2 );

		Partition &partition0 = partitions[partitionIndex0];
		partition0.vertices.add( v0 );
		partition0.vertices.add( v1 );
		partition0.vertices.add( v2 );

		if( partitionIndex1 != partitionIndex0 )
		{
			Partition &partition1 = partitions[partitionIndex1];
			partition1.vertices.add( v0 );
			partition1.vertices.add( v1 );
			partition1.vertices.add( v2 );
		}

		if( partitionIndex2 != partitionIndex0 &&
			partitionIndex2 != partitionIndex1 )
		{
			Partition &partition2 = partitions[partitionIndex2];
			partition2.vertices.add( v0 );
			partition2.vertices.add( v1 );
			partition2.vertices.add( v2 );
		}
	}
}


void Collisions::free_paritions()
{
	if( partitions != nullptr )
	{
		for( usize i = 0; i < partitionsCount; i++ ) { partitions[i].free(); }
		memory_free( partitions );
		partitions = nullptr;
	}
}


bool Collisions::raycast( const float_r3 &ray, float_r3::hit &hit )
{
	return ray_intersect_triangle_list( ray, vertices.data, vertices.count(), hit );
}


bool Collisions::raycast_partitions( const float_r3 &ray, float_r3::hit &hit )
{
	hit.distance = FLOAT_MAX;

	for( usize z = 0; z < partitionsZ; z++ )
	for( usize y = 0; y < partitionsY; y++ )
	for( usize x = 0; x < partitionsX; x++ )
	{
		const usize partitionIndex = get_partition_index( x, y, z );
		const Partition &partition = partitions[partitionIndex];

		if( partition.vertices.count() == 0 ) { continue; }

		float hitDistance = FLOAT_MAX;
		if( !ray_intersects_aabb( ray, partition.xyzMin, partition.xyzMax, hitDistance ) ) { continue; }

		float_r3::hit hitPartition;
		if( ray_intersect_triangle_list( ray, partition.vertices.data, partition.vertices.count(), hitPartition ) &&
			hitPartition.distance < hit.distance )
		{
			hit = hitPartition;
		}
	}

	return hit.distance < FLOAT_MAX;
}


bool Collisions::aabb_sweep( const float_v3 &aabbMin, const float_v3 &aabbMax,
	const float_v3 &position, const float_v3 &delta, AABBSweepHitFloat &hit )
{
	return aabb_sweep_triangle_list( aabbMin, aabbMax, position, delta, vertices.data, vertices.count(), hit );
}


bool Collisions::aabb_sweep_partitions( const float_v3 &aabbMin, const float_v3 &aabbMax,
	const float_v3 &position, const float_v3 &delta, AABBSweepHitFloat &hit )
{
	hit.time = FLOAT_MAX;

	// Calculate the AABB bounds for the entire sweep
	const float_v3 sweepStart = position;
	const float_v3 sweepEnd = float_v3
	{
		position.x + delta.x,
		position.y + delta.y,
		position.z + delta.z
	};

	const float_v3 sweepAABBMin = float_v3
	{
		min( sweepStart.x + aabbMin.x, sweepEnd.x + aabbMin.x ),
		min( sweepStart.y + aabbMin.y, sweepEnd.y + aabbMin.y ),
		min( sweepStart.z + aabbMin.z, sweepEnd.z + aabbMin.z )
	};

	const float_v3 sweepAABBMax = float_v3
	{
		max( sweepStart.x + aabbMax.x, sweepEnd.x + aabbMax.x ),
		max( sweepStart.y + aabbMax.y, sweepEnd.y + aabbMax.y ),
		max( sweepStart.z + aabbMax.z, sweepEnd.z + aabbMax.z )
	};

	// Find all partitions that intersect with the sweep AABB
	for( usize z = 0; z < partitionsZ; z++ )
	for( usize y = 0; y < partitionsY; y++ )
	for( usize x = 0; x < partitionsX; x++ )
	{
		const usize partitionIndex = get_partition_index( x, y, z );
		const Partition &partition = partitions[partitionIndex];

		if( partition.vertices.count() == 0 ) { continue; }

		// Check if partition AABB intersects with sweep AABB
		if( partition.xyzMax.x < sweepAABBMin.x || partition.xyzMin.x > sweepAABBMax.x ||
		    partition.xyzMax.y < sweepAABBMin.y || partition.xyzMin.y > sweepAABBMax.y ||
		    partition.xyzMax.z < sweepAABBMin.z || partition.xyzMin.z > sweepAABBMax.z )
		{
			continue;
		}

		// Test sweep against this partition's triangles
		AABBSweepHitFloat hitPartition;
		if( aabb_sweep_triangle_list( aabbMin, aabbMax, position, delta,
			partition.vertices.data, partition.vertices.count(), hitPartition ) &&
			hitPartition.time < hit.time )
		{
			hit = hitPartition;
		}
	}

	return hit.time < FLOAT_MAX;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void draw_octahedron( float_v3 b0, float_v3 b1, float_v3 b2, float_v3 b3,
	float_v3 t0, float_v3 t1, float_v3 t2, float_v3 t3, u8_v4 color, bool outline )
{
	static GfxVertexBuffer<GfxVertex::BuiltinVertex> vertexBuffer;
	if( vertexBuffer.resource == nullptr ) { vertexBuffer.init( 6 * 6, GfxWriteMode_OVERWRITE ); }

	struct Face
	{
		using Vertex = GfxVertex::BuiltinVertex;

		Face( float_v3 p0, float_v3 p1, float_v3 p2, float_v3 p3, u8_v4 color )
		{
			static u16 u1 = Assets::glyph( Assets::sprite( Sprite::SPRITE_DEFAULT ).glyph ).u1;
			static u16 u2 = u1 + 1;
			static u16 v1 = Assets::glyph( Assets::sprite( Sprite::SPRITE_DEFAULT ).glyph ).v1;
			static u16 v2 = v1 + 1;

			// Triangle 1
			vert[0].position = p0;
			vert[0].uv = { u1, v1 };
			vert[0].color = color;

			vert[1].position = p1;
			vert[1].uv = { u2, v1 };
			vert[1].color = color;

			vert[2].position = p2;
			vert[2].uv = { u1, v2 };
			vert[2].color = color;

			// Triangle 2
			vert[3].position = p3;
			vert[3].uv = { u2, v2 };
			vert[3].color = color;

			vert[4].position = p2;
			vert[4].uv = { u1, v2 };
			vert[4].color = color;

			vert[5].position = p1;
			vert[5].uv = { u2, v1 };
			vert[5].color = color;
		};

		Vertex vert[6];
	};

	vertexBuffer.write_begin();
	vertexBuffer.write( Face( b3, b2, b0, b1, color ) ); // Near
	vertexBuffer.write( Face( t3, b3, t0, t0, color ) ); // Left
	vertexBuffer.write( Face( t2, b2, t1, t1, color ) ); // Right
	vertexBuffer.write( Face( t3, t2, b3, b2, color ) ); // Top
	vertexBuffer.write( Face( t0, t1, b0, b1, color ) ); // Bottom
	vertexBuffer.write( Face( t3, t2, t0, t1, color ) ); // Far
	vertexBuffer.write_end();

	GfxRenderCommand commandDraw;
	commandDraw.shader( Shader::SHADER_DEFAULT );
	commandDraw.depth_function( GfxDepthFunction_LESS );
	commandDraw.raster_fill_mode( outline ? GfxFillMode_WIREFRAME : GfxFillMode_SOLID );
	Gfx::render_command_execute( commandDraw, []()
		{
			Gfx::draw_vertex_buffer( vertexBuffer );
		} );
}


static void draw_octahedron( float_v3 corner, float_v3 size, u8_v4 color, bool outline )
{
	const float_v3 b0 = { corner.x, corner.y, corner.z };
	const float_v3 b1 = { corner.x + size.x, corner.y, corner.z };
	const float_v3 b2 = { corner.x + size.x, corner.y + size.y, corner.z };
	const float_v3 b3 = { corner.x, corner.y + size.y, corner.z };

	const float_v3 t0 = { corner.x, corner.y, corner.z + size.z };
	const float_v3 t1 = { corner.x + size.x, corner.y, corner.z + size.z };
	const float_v3 t2 = { corner.x + size.x, corner.y + size.y, corner.z + size.z };
	const float_v3 t3 = { corner.x, corner.y + size.y, corner.z + size.z };

	draw_octahedron( b0, b1, b2, b3, t0, t1, t2, t3, color, outline );
}


void Collisions::draw_debug( Delta delta )
{
	static GfxVertexBuffer<GfxVertex::VertexPosition> vertexBuffer;
	if( vertexBuffer.resource == nullptr ) { vertexBuffer.init( 10000, GfxWriteMode_OVERWRITE ); }

	Random random;
	random.seed( 0x94DFD06A );

	//PrintLn( "%llu", partitionsCount );

	for( usize i = 0; i < partitionsCount; i++ )
	{
		vertexBuffer.write_begin();
		vertexBuffer.write( partitions[i].vertices.data, partitions[i].vertices.count() * sizeof( float_v3 ) );
		vertexBuffer.write_end();


		float distance;
		float_r3 ray = float_r3 { float_v3 { camera.position }, camera.forward };
		bool intersecting = ray_intersects_aabb( ray, partitions[i].xyzMin, partitions[i].xyzMax, distance );

		//PrintLn( "%llu: %llu", i, partitions[i].count() );

		GfxRenderCommand drawPartition;
		drawPartition.shader( Shader::sh_position );
		drawPartition.depth_function( GfxDepthFunction_LESS_EQUALS );
		Gfx::render_command_execute( drawPartition, [&]()
			{
				Color color = Color
				{
					random.next_u8( 255 ),
					random.next_u8( 255 ),
					random.next_u8( 255 ),
					100,
				};

				if( intersecting ) { color = Color { 255, 255, 255, 100 }; }

				GfxUniformBuffer::UniformPartition.color = color;
				GfxUniformBuffer::UniformPartition.upload();

				Gfx::draw_vertex_buffer( vertexBuffer );
			} );

		if( intersecting )
		{
			draw_octahedron( partitions[i].xyzMin,partitions[i].xyzMax - partitions[i].xyzMin, c_yellow, true );
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////