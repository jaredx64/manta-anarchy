#include <model.hpp>

#include <utility.hpp>

#include <manta/console.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void StaticModel::init( Model model )
{
	this->model = model;
	const Assets::ModelEntry &modelEntry = Assets::model( model );

	MemoryAssert( vertexBuffer == nullptr );
	vertexBuffer = reinterpret_cast<GfxVertexBuffer<GfxVertex::VertexForward> *>(
		memory_alloc( sizeof( GfxVertexBuffer<GfxVertex::VertexForward> ) * modelEntry.meshCount ) );
	MemoryAssert( indexBuffer == nullptr );
	indexBuffer = reinterpret_cast<GfxIndexBuffer *>(
		memory_alloc( sizeof( GfxIndexBuffer ) * modelEntry.meshCount ) );

	for( u8 i = 0; i < modelEntry.meshCount; i++ )
	{
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[i] ); // TODO

		const u32 vertexCount = meshEntry.sizeVertex / sizeof( GfxVertex::VertexForward );
		const u32 indexCount = meshEntry.sizeIndex / sizeof( u32 );

		new ( &vertexBuffer[i] ) GfxVertexBuffer<GfxVertex::VertexForward>();
		new ( &indexBuffer[i] ) GfxVertexBuffer<GfxIndexBuffer>();

		byte *vertexData = Assets::binary_load( meshEntry.offsetVertex, meshEntry.sizeVertex );
		byte *indexData = Assets::binary_load( meshEntry.offsetIndex, meshEntry.sizeIndex );
		if( vertexData == nullptr || indexData == nullptr )
		{
			Assets::binary_free( vertexData );
			Assets::binary_free( indexData );
			Error( "StaticModel: failed to load mesh %u from binary", i );
			continue;
		}

		vertexBuffer[i].init( vertexCount, GfxWriteMode_OVERWRITE );
		vertexBuffer[i].write_begin();
		vertexBuffer[i].write( vertexData, meshEntry.sizeVertex );
		vertexBuffer[i].write_end();

		const double ratio = static_cast<double>( indexCount ) / static_cast<double>( vertexCount );
		indexBuffer[i].init( indexData, meshEntry.sizeIndex, ratio, GfxIndexBufferFormat_U32 );

		Assets::binary_free( vertexData );
		Assets::binary_free( indexData );
	}
}


void StaticModel::free()
{
	const Assets::ModelEntry &modelEntry = Assets::model( model );

	for( u8 i = 0; i < modelEntry.meshCount; i++ )
	{
		if( vertexBuffer[i].is_initialized() ) { vertexBuffer[i].free(); }
		if( indexBuffer[i].is_initialized() ) { indexBuffer[i].free(); }
	}

	if( vertexBuffer != nullptr )
	{
		memory_free( vertexBuffer );
		vertexBuffer = nullptr;
	}

	if( indexBuffer != nullptr )
	{
		memory_free( indexBuffer );
		indexBuffer = nullptr;
	}
}


void StaticModel::draw( float_v3 position, float_v3 scale, float_v3 rotation, Skin skin )
{
	double_m44 matrixWorld = double_m44_build_identity();
	double_m44 matrixScale = double_m44_build_scaling( scale.x, scale.y, scale.z );
	matrixWorld = double_m44_multiply( matrixScale, matrixWorld );
	double_m44 matrixRoll = double_m44_build_rotation_x( rotation.x * DEG2RAD );
	double_m44 matrixPitch = double_m44_build_rotation_y( rotation.y * DEG2RAD );
	double_m44 matrixYaw = double_m44_build_rotation_z( rotation.z * DEG2RAD );
	matrixWorld = double_m44_multiply( matrixRoll, matrixWorld );
	matrixWorld = double_m44_multiply( matrixYaw, matrixWorld );
	matrixWorld = double_m44_multiply( matrixPitch, matrixWorld );
	double_m44 matrixTranslation = double_m44_build_translation( position.x, position.y, position.z );
	matrixWorld = double_m44_multiply( matrixTranslation, matrixWorld );

	Gfx::set_matrix_model( matrixWorld );

	const Assets::ModelEntry &modelEntry = Assets::model( model );
	const Assets::SkinEntry &skinEntry = Assets::skin( skin );

	for( u8 i = 0; i < modelEntry.meshCount; i++ )
	{
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[i] );
		const Assets::MaterialEntry &materialEntry = Assets::material( skinEntry.materials[meshEntry.skinSlotIndex] );
		Gfx::bind_texture( 0, materialEntry.textures[Assets::MaterialTextureSlot_Color] );
		Gfx::bind_texture( 1, materialEntry.textures[Assets::MaterialTextureSlot_Normal] );
		Gfx::bind_texture( 2, materialEntry.textures[Assets::MaterialTextureSlot_Specular] );
		Gfx::draw_vertex_buffer_indexed( vertexBuffer[i], indexBuffer[i] );
	}
}


void StaticModel::draw( float_v3 position, float_v3 scale, float_m44 matrixRotation, Skin skin )
{
	double_m44 matrixWorld = double_m44_build_identity();
	double_m44 matrixScale = double_m44_build_scaling( scale.x, scale.y, scale.z );
	matrixWorld = double_m44_multiply( matrixScale, matrixWorld );
	matrixWorld = double_m44_multiply( matrixRotation, matrixWorld );
	double_m44 matrixTranslation = double_m44_build_translation( position.x, position.y, position.z );
	matrixWorld = double_m44_multiply( matrixTranslation, matrixWorld );

	Gfx::set_matrix_model( matrixWorld );

	const Assets::ModelEntry &modelEntry = Assets::model( model );
	const Assets::SkinEntry &skinEntry = Assets::skin( skin );

	Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_LINEAR );
	for( u8 i = 0; i < modelEntry.meshCount; i++ )
	{
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[i] );
		const Assets::MaterialEntry &materialEntry = Assets::material( skinEntry.materials[meshEntry.skinSlotIndex] );
		Gfx::bind_texture( 0, materialEntry.textures[Assets::MaterialTextureSlot_Color] );
		Gfx::bind_texture( 1, materialEntry.textures[Assets::MaterialTextureSlot_Normal] );
		Gfx::bind_texture( 2, materialEntry.textures[Assets::MaterialTextureSlot_Specular] );
		Gfx::draw_vertex_buffer_indexed( vertexBuffer[i], indexBuffer[i] );
	}
	Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_NEAREST );
}


void StaticModel::draw_debug_aabb( float_v3 position, float_v3 scale, float_v3 rotation )
{
	double_m44 matrixWorld = double_m44_build_identity();
	double_m44 matrixScale = double_m44_build_scaling( scale.x, scale.y, scale.z );
	matrixWorld = double_m44_multiply( matrixScale, matrixWorld );
	double_m44 matrixRoll = double_m44_build_rotation_x( rotation.x * DEG2RAD );
	double_m44 matrixPitch = double_m44_build_rotation_y( rotation.y * DEG2RAD );
	double_m44 matrixYaw = double_m44_build_rotation_z( rotation.z * DEG2RAD );
	matrixWorld = double_m44_multiply( matrixRoll, matrixWorld );
	matrixWorld = double_m44_multiply( matrixPitch, matrixWorld );
	matrixWorld = double_m44_multiply( matrixYaw, matrixWorld );
	double_m44 matrixTranslation = double_m44_build_translation( position.x, position.y, position.z );
	matrixWorld = double_m44_multiply( matrixTranslation, matrixWorld );

	Gfx::set_matrix_model( matrixWorld );

	const Assets::ModelEntry &modelEntry = Assets::model( model );
	for( u8 i = 0; i < modelEntry.meshCount; i++ )
	{
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[i] );

		const float_v3 lTL = float_v3 { meshEntry.x1, meshEntry.y1, meshEntry.z1 }.multiply( matrixWorld );
		const float_v3 lTR = float_v3 { meshEntry.x2, meshEntry.y1, meshEntry.z1 }.multiply( matrixWorld );
		const float_v3 lBL = float_v3 { meshEntry.x1, meshEntry.y2, meshEntry.z1 }.multiply( matrixWorld );
		const float_v3 lBR = float_v3 { meshEntry.x2, meshEntry.y2, meshEntry.z1 }.multiply( matrixWorld );
		const float_v3 hTL = float_v3 { meshEntry.x1, meshEntry.y1, meshEntry.z2 }.multiply( matrixWorld );
		const float_v3 hTR = float_v3 { meshEntry.x2, meshEntry.y1, meshEntry.z2 }.multiply( matrixWorld );
		const float_v3 hBL = float_v3 { meshEntry.x1, meshEntry.y2, meshEntry.z2 }.multiply( matrixWorld );
		const float_v3 hBR = float_v3 { meshEntry.x2, meshEntry.y2, meshEntry.z2 }.multiply( matrixWorld );

		const Color c = c_red;
		draw_line_3d( lTL, lTR, 1, c, c );
		draw_line_3d( lBL, lBR, 1, c, c );
		draw_line_3d( lTL, lBL, 1, c, c );
		draw_line_3d( lTR, lBR, 1, c, c );

		draw_line_3d( hTL, hTR, 1, c, c );
		draw_line_3d( hBL, hBR, 1, c, c );
		draw_line_3d( hTL, hBL, 1, c, c );
		draw_line_3d( hTR, hBR, 1, c, c );

		draw_line_3d( lTL, hTL, 1, c, c );
		draw_line_3d( lTR, hTR, 1, c, c );
		draw_line_3d( lBL, hBL, 1, c, c );
		draw_line_3d( lBR, hBR, 1, c, c );
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


void StaticModelPosition::init( Model model )
{
	this->model = model;
	const Assets::ModelEntry &modelEntry = Assets::model( model );

	MemoryAssert( vertexBuffer == nullptr );
	vertexBuffer = reinterpret_cast<GfxVertexBuffer<GfxVertex::VertexPosition> *>(
		memory_alloc( sizeof( GfxVertexBuffer<GfxVertex::VertexPosition> ) * modelEntry.meshCount ) );
	MemoryAssert( indexBuffer == nullptr );
	indexBuffer = reinterpret_cast<GfxIndexBuffer *>(
		memory_alloc( sizeof( GfxIndexBuffer ) * modelEntry.meshCount ) );

	for( u8 i = 0; i < modelEntry.meshCount; i++ )
	{
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[i] ); // TODO

		const u32 vertexCount = meshEntry.sizeVertex / sizeof( GfxVertex::VertexPosition );
		const u32 indexCount = meshEntry.sizeIndex / sizeof( u32 );

		new ( &vertexBuffer[i] ) GfxVertexBuffer<GfxVertex::VertexPosition>();
		new ( &indexBuffer[i] ) GfxVertexBuffer<GfxIndexBuffer>();

		byte *vertexData = Assets::binary_load( meshEntry.offsetVertex, meshEntry.sizeVertex );
		byte *indexData = Assets::binary_load( meshEntry.offsetIndex, meshEntry.sizeIndex );
		if( vertexData == nullptr || indexData == nullptr )
		{
			Assets::binary_free( vertexData );
			Assets::binary_free( indexData );
			Error( "StaticModelPosition: failed to load mesh %u from binary", i );
			continue;
		}

		vertexBuffer[i].init( vertexCount, GfxWriteMode_OVERWRITE );
		vertexBuffer[i].write_begin();
		vertexBuffer[i].write( vertexData, meshEntry.sizeVertex );
		vertexBuffer[i].write_end();

		const double ratio = static_cast<double>( indexCount ) / static_cast<double>( vertexCount );
		indexBuffer[i].init( indexData, meshEntry.sizeIndex, ratio, GfxIndexBufferFormat_U32 );

		Assets::binary_free( vertexData );
		Assets::binary_free( indexData );
	}
}


void StaticModelPosition::free()
{
	const Assets::ModelEntry &modelEntry = Assets::model( model );

	for( u8 i = 0; i < modelEntry.meshCount; i++ )
	{
		vertexBuffer[i].free();
		indexBuffer[i].free();
	}

	memory_free( vertexBuffer );
	vertexBuffer = nullptr;

	memory_free( indexBuffer );
	indexBuffer = nullptr;
}


void StaticModelPosition::draw( float_v3 position, float_v3 scale, float_v3 rotation, Skin skin )
{
	double_m44 matrixWorld = double_m44_build_identity();
	double_m44 matrixScale = double_m44_build_scaling( scale.x, scale.y, scale.z );
	matrixWorld = double_m44_multiply( matrixScale, matrixWorld );
	double_m44 matrixRoll = double_m44_build_rotation_x( rotation.x * DEG2RAD );
	double_m44 matrixPitch = double_m44_build_rotation_y( rotation.y * DEG2RAD );
	double_m44 matrixYaw = double_m44_build_rotation_z( rotation.z * DEG2RAD );
	matrixWorld = double_m44_multiply( matrixRoll, matrixWorld );
	matrixWorld = double_m44_multiply( matrixYaw, matrixWorld );
	matrixWorld = double_m44_multiply( matrixPitch, matrixWorld );
	double_m44 matrixTranslation = double_m44_build_translation( position.x, position.y, position.z );
	matrixWorld = double_m44_multiply( matrixTranslation, matrixWorld );

	Gfx::set_matrix_model( matrixWorld );

	const Assets::ModelEntry &modelEntry = Assets::model( model );
	const Assets::SkinEntry &skinEntry = Assets::skin( skin );

	Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_LINEAR );
	for( u8 i = 0; i < modelEntry.meshCount; i++ )
	{
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[i] );
		const Assets::MaterialEntry &materialEntry = Assets::material( skinEntry.materials[meshEntry.skinSlotIndex] );
		Gfx::bind_texture( 0, materialEntry.textures[Assets::MaterialTextureSlot_Color] );
		Gfx::bind_texture( 1, materialEntry.textures[Assets::MaterialTextureSlot_Normal] );
		Gfx::bind_texture( 2, materialEntry.textures[Assets::MaterialTextureSlot_Specular] );
		Gfx::draw_vertex_buffer_indexed( vertexBuffer[i], indexBuffer[i] );
	}
	Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_NEAREST );
}


void StaticModelPosition::draw( float_v3 position, float_v3 scale, float_m44 matrixRotation, Skin skin )
{
	double_m44 matrixWorld = double_m44_build_identity();
	double_m44 matrixScale = double_m44_build_scaling( scale.x, scale.y, scale.z );
	matrixWorld = double_m44_multiply( matrixScale, matrixWorld );
	matrixWorld = double_m44_multiply( matrixRotation, matrixWorld );
	double_m44 matrixTranslation = double_m44_build_translation( position.x, position.y, position.z );
	matrixWorld = double_m44_multiply( matrixTranslation, matrixWorld );

	Gfx::set_matrix_model( matrixWorld );

	const Assets::ModelEntry &modelEntry = Assets::model( model );
	const Assets::SkinEntry &skinEntry = Assets::skin( skin );

	Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_LINEAR );
	for( u8 i = 0; i < modelEntry.meshCount; i++ )
	{
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[i] );
		const Assets::MaterialEntry &materialEntry = Assets::material( skinEntry.materials[meshEntry.skinSlotIndex] );
		Gfx::bind_texture( 0, materialEntry.textures[Assets::MaterialTextureSlot_Color] );
		Gfx::bind_texture( 1, materialEntry.textures[Assets::MaterialTextureSlot_Normal] );
		Gfx::bind_texture( 2, materialEntry.textures[Assets::MaterialTextureSlot_Specular] );
		Gfx::draw_vertex_buffer_indexed( vertexBuffer[i], indexBuffer[i] );
	}
	Gfx::sampler_filtering_mode( GfxSamplerFilteringMode_NEAREST );
}


void StaticModelPosition::draw_debug_aabb( float_v3 position, float_v3 scale, float_v3 rotation )
{
	double_m44 matrixWorld = double_m44_build_identity();
	double_m44 matrixScale = double_m44_build_scaling( scale.x, scale.y, scale.z );
	matrixWorld = double_m44_multiply( matrixScale, matrixWorld );
	double_m44 matrixRoll = double_m44_build_rotation_x( rotation.x * DEG2RAD );
	double_m44 matrixPitch = double_m44_build_rotation_y( rotation.y * DEG2RAD );
	double_m44 matrixYaw = double_m44_build_rotation_z( rotation.z * DEG2RAD );
	matrixWorld = double_m44_multiply( matrixRoll, matrixWorld );
	matrixWorld = double_m44_multiply( matrixPitch, matrixWorld );
	matrixWorld = double_m44_multiply( matrixYaw, matrixWorld );
	double_m44 matrixTranslation = double_m44_build_translation( position.x, position.y, position.z );
	matrixWorld = double_m44_multiply( matrixTranslation, matrixWorld );

	Gfx::set_matrix_model( matrixWorld );

	const Assets::ModelEntry &modelEntry = Assets::model( model );
	for( u8 i = 0; i < modelEntry.meshCount; i++ )
	{
		const Assets::MeshEntry &meshEntry = Assets::mesh( modelEntry.meshes[i] );

		const float_v3 lTL = float_v3 { meshEntry.x1, meshEntry.y1, meshEntry.z1 }.multiply( matrixWorld );
		const float_v3 lTR = float_v3 { meshEntry.x2, meshEntry.y1, meshEntry.z1 }.multiply( matrixWorld );
		const float_v3 lBL = float_v3 { meshEntry.x1, meshEntry.y2, meshEntry.z1 }.multiply( matrixWorld );
		const float_v3 lBR = float_v3 { meshEntry.x2, meshEntry.y2, meshEntry.z1 }.multiply( matrixWorld );
		const float_v3 hTL = float_v3 { meshEntry.x1, meshEntry.y1, meshEntry.z2 }.multiply( matrixWorld );
		const float_v3 hTR = float_v3 { meshEntry.x2, meshEntry.y1, meshEntry.z2 }.multiply( matrixWorld );
		const float_v3 hBL = float_v3 { meshEntry.x1, meshEntry.y2, meshEntry.z2 }.multiply( matrixWorld );
		const float_v3 hBR = float_v3 { meshEntry.x2, meshEntry.y2, meshEntry.z2 }.multiply( matrixWorld );

		const Color c = c_red;
		draw_line_3d( lTL, lTR, 1, c, c );
		draw_line_3d( lBL, lBR, 1, c, c );
		draw_line_3d( lTL, lBL, 1, c, c );
		draw_line_3d( lTR, lBR, 1, c, c );

		draw_line_3d( hTL, hTR, 1, c, c );
		draw_line_3d( hBL, hBR, 1, c, c );
		draw_line_3d( hTL, hBL, 1, c, c );
		draw_line_3d( hTR, hBR, 1, c, c );

		draw_line_3d( lTL, hTL, 1, c, c );
		draw_line_3d( lTR, hTR, 1, c, c );
		draw_line_3d( lBL, hBL, 1, c, c );
		draw_line_3d( lBR, hBR, 1, c, c );
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////