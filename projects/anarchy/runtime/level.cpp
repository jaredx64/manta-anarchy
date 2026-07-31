#include <level.hpp>

#include <vendor/stdio.hpp>

#include <core/string.hpp>

#include <manta/filesystem.hpp>
#include <manta/console.hpp>

#include <utility.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static constexpr u32 SKY_SPHERE_RESOLUTION = 32;
static Texture textureSky = Texture::tex_sky_overcast;

static bool DEBUG_LEVEL_NORMALS = false;
DVAR( DEBUG_LEVEL_NORMALS );

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Level::load( LevelID id )
{
	Assert( id != LevelID_NULL );
	if( levelID == id ) { return true; }
	if( levelID != id && levelID != LevelID_NULL ) { this->unload(); }

	// Model
	levelID = id;
	model.init( LEVEL_MODEL[levelID] );

	// Collisions
	collision.init();
	const Assets::ModelEntry &modelEntry = Assets::model( LEVEL_MODEL[levelID] );
	for( u32 meshIndex = 0; meshIndex < modelEntry.meshCount; meshIndex++ )
	{
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[meshIndex] );

		const u32 meshIndicesCount = meshEntry.sizeIndex / sizeof( u32 );
		byte *indexData = Assets::binary_load( meshEntry.offsetIndex, meshEntry.sizeIndex );
		const u32 *meshIndices = reinterpret_cast<u32 *>( indexData );

		const u32 meshVerticesCount = meshEntry.sizeVertex / sizeof( GfxVertex::VertexForward );
		byte *vertexData = Assets::binary_load( meshEntry.offsetVertex, meshEntry.sizeVertex );
		if( indexData == nullptr || vertexData == nullptr )
		{
			Assets::binary_free( indexData );
			Assets::binary_free( vertexData );
			Error( "Level: failed to load collision mesh from binary" );
			continue;
		}
		const GfxVertex::VertexForward *meshVertices = reinterpret_cast<GfxVertex::VertexForward *>( vertexData );

		for( u32 indexIndex = 0; indexIndex < meshIndicesCount; indexIndex += 3 )
		{
			const GfxVertex::VertexForward &t0 = meshVertices[meshIndices[indexIndex + 0]];
			const GfxVertex::VertexForward &t1 = meshVertices[meshIndices[indexIndex + 1]];
			const GfxVertex::VertexForward &t2 = meshVertices[meshIndices[indexIndex + 2]];
			collision.vertices.add( t0.position );
			collision.vertices.add( t1.position );
			collision.vertices.add( t2.position );
		}

		Assets::binary_free( indexData );
		Assets::binary_free( vertexData );
	}
	collision.init_paritions();

	// Sky
	// TODO: Move this
	if( vertexBufferSky.is_initialized() ) { vertexBufferSky.free(); }
	if( indexBufferSky.is_initialized() ) { indexBufferSky.free(); }

	List<float_v3> positions;
	positions.init();
	List<float_v2> uvs;
	uvs.init();
	List<u32> indices;
	indices.init();

	const u32 count = sphere_generate_geometry_latlon( SKY_SPHERE_RESOLUTION, &positions, nullptr, &uvs, &indices );

	vertexBufferSky.init( count, GfxWriteMode_OVERWRITE );
	vertexBufferSky.write_begin();
	for( u32 i = 0; i < count; i++ )
	{
		float_v3 xyz = positions[i];
		u16_v2 uv = u16_v2 { static_cast<u16>( uvs[i].x * U16_MAX ), static_cast<u16>( uvs[i].y * U16_MAX ) };
		vertexBufferSky.write( GfxVertex::BuiltinVertex { xyz, uv, u8_v4 { 255, 255, 255, 255 } } );
	}
	vertexBufferSky.write_end();

	indexBufferSky.init( indices.data, indices.count() * sizeof( u32 ),
		static_cast<double>( indices.count() ) / positions.count(), GfxIndexBufferFormat_U32 );

	positions.free();
	uvs.free();
	indices.free();

	return true;
}


void Level::unload()
{
	// Sky
	if( vertexBufferSky.is_initialized() ) { vertexBufferSky.free(); }
	if( indexBufferSky.is_initialized() ) { indexBufferSky.free(); }

	// Collisions
	collision.free_paritions();
	collision.free();

	// Model
	model.free();

	levelID = LevelID_NULL;
}

#if 0
#include <manta/textures.hpp>

bool Level::load( void *data, const usize size )
{
	Level::Wall wall;
	Level::Floor floor;
	GfxVertex::VertexForward vertex;

	List<double_v3> triangles;
	triangles.init();

	String oPositions = "";
	String oUVs = "";
	String oNormals = "";
	String oFaces = "";
	String oObj = "";
	String oMTL = "";
	int total = 0;
	List<Material> materials;
	materials.init();

	float position[3];
	float normal[3];
	float uv[2];

	// Pointer iteration
	const char *ptr = reinterpret_cast<const char *>( data );
	const char *end = ptr + size;

	char line[512];

	auto next_line = [&]( char *out, int maxlen ) -> bool
	{
		if( ptr >= end ) { return false; }
		int len = 0;
		while( ptr < end && *ptr != '\n' && len < maxlen - 1 ) { out[len++] = *ptr++; }
		if( ptr < end && *ptr == '\n' ) { ptr++; } // Skip newline
		out[len] = '\0';
		return len > 0;
	};

	while( next_line( line, sizeof( line ) ) )
	{
		// Skip Empty Lines
		if( line[0] == '\n' || line[0] == '\0' ) { continue; }

		// Walls
		if( strncmp( line, "wall", 4 ) == 0 )
		{
			int count = 0;
			if( sscanf( line, "wall %d", &count ) != 1 ) { return false; }

			for( int i = 0; i < count; i++ )
			{
				// Scan next line
				if( !next_line( line, sizeof( line ) ) ) { return false; }

				// Extract x1, y1, z1, x2, y2, z2
				if( sscanf( line, "%f %f %f %f %f %f",
					&wall.x1, &wall.y1, &wall.z1, &wall.x2, &wall.y2, &wall.z2 ) != 6 )
				{
					return false;
				}

				// Append Wall
				walls.add( wall );
			}
		}
		// Floors
		else if( strncmp( line, "floor", 5 ) == 0 )
		{
			int count = 0;
			if( sscanf( line, "floor %d", &count ) != 1 ) { return false; }

			for( int i = 0; i < count; i++ )
			{
				// Scan next line
				if( !next_line( line, sizeof( line ) ) ) { return false; }

				// Extract x1, y1, z1, x2, y2, z2
				if( sscanf( line, "%f %f %f %f %f %f",
					&floor.x1, &floor.y1, &floor.z1, &floor.x2, &floor.y2, &floor.z2 ) != 6 )
				{
					return false;
				}

				// Append floor
				floors.add( floor );
			}
		}
		// Materials
		else if( strncmp( line, "material", 8 ) == 0 )
		{
			int material = 0;
			int count = 0;

			if( sscanf( line, "material %d %d", &material, &count ) != 2 )
			{
				return false;
			}

			oFaces.append( "usemtl mat_" ).append( LEVEL_MATERIAL_NAME[material] ).append( "\n" );
			materials.add( material );

			vertexBufferMaterial[material].init( static_cast<u32>( count ), GfxWriteMode_OVERWRITE );

			vertexBufferMaterial[material].write_begin();
			for( int i = 0; i < count; i++ )
			{
				// Scan next line
				if( !next_line( line, sizeof( line ) ) ) { return false; }

				// Extract x, y, z, u, v, nx, ny, nz
				if( sscanf( line, "%f %f %f %f %f %f %f %f",
					&position[0], &position[1], &position[2],
					&uv[0], &uv[1], &normal[0], &normal[1], &normal[2] ) != 8 )
				{
					vertexBufferMaterial[material].write_end();
					vertexBufferMaterial[material].free();
					triangles.free();
					PrintLn( "%s", line );
					return false;
				}

				vertex.position.x = position[0];
				vertex.position.y = position[1];
				vertex.position.z = position[2];
				vertex.normal.x = normal[0];
				vertex.normal.y = normal[1];
				vertex.normal.z = normal[2];
				vertex.tangent.x = 1.0f;
				vertex.tangent.y = 0.0f;
				vertex.tangent.z = 0.0;
				vertex.uv.x = static_cast<u16>( uv[0] * U16_MAX );
				vertex.uv.y = static_cast<u16>( uv[1] * U16_MAX );

				vertexBufferMaterial[material].write( vertex );
				triangles.add( double_v3 { position[0], position[1], position[2] } );

				// Output OBJ
				oPositions.append( "v " ).append( position[0] );
				oPositions.append( " " ).append( position[1] );
				oPositions.append( " " ).append( position[2] );
				oPositions.append( "\n" );
				oUVs.append( "vt " ).append( uv[0] );
				oUVs.append( " " ).append( uv[1] );
				oUVs.append( "\n" );
				oNormals.append( "vn " ).append( normal[0] );
				oNormals.append( " " ).append( normal[1] );
				oNormals.append( " " ).append( normal[2] );
				oNormals.append( "\n" );
				total++;

				if( total % 3 == 0 )
				{
					oFaces.append( "f " );
					oFaces.append( total - 2 ).append( "/" ).append( total - 2 ).append( "/" ).append( total - 2 );
					oFaces.append( " " );
					oFaces.append( total - 1 ).append( "/" ).append( total - 1 ).append( "/" ).append( total - 1 );
					oFaces.append( " " );
					oFaces.append( total - 0 ).append( "/" ).append( total - 0 ).append( "/" ).append( total - 0 );
					oFaces.append( "\n" );
				}
			}
			vertexBufferMaterial[material].write_end();
		}
	}

	directory_delete( "map" );
	directory_create( "map" );
	directory_create( "map/textures" );

	oObj.append( "mtllib level.mtl\n" );
	oObj.append( oPositions );
	oObj.append( oUVs );
	oObj.append( oNormals );
	oObj.append( oFaces );
	oObj.save( "map/level.obj" );

	for( const Material &material : materials )
	{
		oMTL.append( "newmtl mat_" ).append( LEVEL_MATERIAL_NAME[material] ).append( "\n" );
		oMTL.append( "map_Kd textures/" ).append( LEVEL_MATERIAL_NAME[material] ).append( "_color.png\n\n" );

		const Texture &t = Assets::material_get_texture( LEVEL_MATERIAL[material], Assets::MaterialTextureSlot_Color );
		const Assets::TextureEntry &tE = Assets::texture( t );

		Texture2DBuffer texture;
		texture.init( tE.width, tE.height );
		byte *data = Assets::binary_load( tE.offset, tE.size, tE.sizeUncompressed );
		if( data != nullptr )
		{
			memory_copy( texture.data, data, tE.width * tE.height * sizeof( Color ) );
			Assets::binary_free( data );
		}

		char pathTexture[PATH_SIZE];
		snprintf( pathTexture, sizeof( pathTexture ), "map/textures/%s_color.png", LEVEL_MATERIAL_NAME[material] );
		texture.save( pathTexture );
		texture.free();
	}
	oMTL.save( "map/level.mtl" );
	materials.free();


	// TODO: Temporary
	verticesCount = triangles.count();
	vertices = reinterpret_cast<float_v3 *>( memory_alloc( verticesCount * sizeof( float_v3 ) ) );
	for( usize i = 0; i < verticesCount; i++ )
	{
		const float_v3 position = static_cast<float_v3>( triangles[i] );
		vertices[i] = position;
		collision.vertices.add( position ); // TODO: definitely remove this
	}
	triangles.free();

	return true;
}
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Level::draw_sky( Delta delta )
{
	Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_LINEAR );
	Gfx::bind_texture( 0, textureSky );
	Gfx::draw_vertex_buffer_indexed( vertexBufferSky, indexBufferSky );
}


void Level::draw_level( Delta delta )
{
	if( levelID == LevelID_NULL ) { return; }

	Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_ANISOTROPIC );
	Gfx::sampler_filtering_anisotropy( 16 );

	const float_v3 position = float_v3 { 0.0f, 0.0f, 0.0f };
	const float_v3 scale = float_v3 { 1.0f, 1.0f, 1.0f };
	const float_v3 rotation = float_v3 { 0.0f, 0.0f, 0.0f };

	model.draw( position, scale, rotation, LEVEL_SKINS[levelID] );
}


void Level::draw_mesh( Delta delta )
{
	// ...
}


void Level::draw_normals( Delta delta )
{
	if( levelID == LevelID_NULL ) { return; }
	if( !DEBUG_LEVEL_NORMALS ) { return; }

	const Assets::ModelEntry &modelEntry = Assets::model( LEVEL_MODEL[levelID] );
	for( u8 i = 0; i < modelEntry.meshCount; i++ )
	{
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[i] ); // TODO
		const u32 vertexCount = meshEntry.sizeVertex / sizeof( GfxVertex::VertexForward );
		const u32 indexCount = meshEntry.sizeIndex / sizeof( u32 );

		byte *vertexData = Assets::binary_load( meshEntry.offsetVertex, meshEntry.sizeVertex );
		byte *indexData = Assets::binary_load( meshEntry.offsetIndex, meshEntry.sizeIndex );
		if( vertexData == nullptr || indexData == nullptr )
		{
			Assets::binary_free( vertexData );
			Assets::binary_free( indexData );
			Error( "Level: failed to load normals mesh from binary" );
			continue;
		}
		const GfxVertex::VertexForward *vertices = reinterpret_cast<GfxVertex::VertexForward *>( vertexData );
		const u32 *indices = reinterpret_cast<u32 *>( indexData );

		for( u32 i = 0; i < indexCount; i += 3 )
		{
			const u32 i0 = indices[i + 0];
			const u32 i1 = indices[i + 1];
			const u32 i2 = indices[i + 2];

			const GfxVertex::VertexForward &v0 = vertices[i0];
			const GfxVertex::VertexForward &v1 = vertices[i1];
			const GfxVertex::VertexForward &v2 = vertices[i2];

			float_v3 n = float_v3_normalize( ( v0.normal + v1.normal + v2.normal ) * 0.333f );
			float_v3 t = float_v3_normalize( ( v0.tangent + v1.tangent + v2.tangent ) * 0.333f );
			float_v3 b = float_v3_cross( n, t );

			float_v3 p0 = ( v0.position + v1.position + v2.position ) * 0.333f + n * 0.25f;
			float_v3 pNormal = p0 + n * 2.0f;
			float_v3 pTangent = p0 + t * 2.0f;
			float_v3 pBitangent = p0 + b * 2.0f;

			draw_line_3d( p0, pNormal, 2, c_blue, c_blue );
			draw_line_3d( p0, pTangent, 2, c_red, c_red );
			draw_line_3d( p0, pBitangent, 2, c_lime, c_lime );
		}

		Assets::binary_free( vertexData );
		Assets::binary_free( indexData );
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////