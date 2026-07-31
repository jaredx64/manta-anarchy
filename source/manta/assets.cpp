#include <manta/assets.hpp>

#include <core/string.hpp>

#include <manta/filesystem.hpp>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Assets
{
	char binaryPath[PATH_SIZE];
	File binary;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool CoreAssets::init()
{
	strjoin( Assets::binaryPath, EXECUTABLE_DIRECTORY, SLASH, EXECUTABLE_NAME, ".bin" );

	Assets::binary.open( Assets::binaryPath );
	ErrorReturnIf( !Assets::binary, false, "Assets: Failed to open binary file: %s", Assets::binaryPath );

	return true;
}


bool CoreAssets::free()
{
	Assets::binary.close();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Assets::binary_read( usize offset, usize size, void *destination )
{
	ErrorReturnIf( Assets::binary.data == nullptr, false, "Assets: Binary is not open" );
	ErrorReturnIf( offset + size < offset || offset + size > Assets::binary.size, false,
		"Assets: Binary read of %llu bytes at offset %llu is out of bounds", size, offset );

	memory_copy( destination, &Assets::binary.data[offset], size );
	return true;
}


byte *Assets::binary_load( usize offset, usize size )
{
	void *data = nullptr;
	if( !memory_try_alloc( data, size ) )
	{
		ErrorReturnMsg( nullptr, "Assets: Failed to allocate %llu bytes for binary load", size );
	}

	if( !Assets::binary_read( offset, size, data ) )
	{
		memory_free( data );
		return nullptr;
	}

	return reinterpret_cast<byte *>( data );
}


void Assets::binary_free( void *data )
{
	if( data != nullptr ) { memory_free( data ); }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Assets::DataAssetEntry &Assets::data_asset( DataAsset asset )
{
	Assert( asset < CoreAssets::dataAssetCount );
	return CoreAssets::dataAssets[asset];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Assets::TextureEntry &Assets::texture( Texture texture )
{
	Assert( texture < CoreAssets::textureCount );
	return CoreAssets::textures[texture];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Assets::GlyphEntry &Assets::glyph( const u32 glyph )
{
	Assert( glyph < CoreAssets::glyphCount );
	return CoreAssets::glyphs[glyph];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Assets::SpriteEntry &Assets::sprite( Sprite sprite )
{
	Assert( sprite < CoreAssets::spriteCount );
	return CoreAssets::sprites[sprite];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Assets::MaterialEntry &Assets::material( Material material )
{
	Assert( material < CoreAssets::materialCount );
	return CoreAssets::materials[material];
}


const Texture Assets::material_get_texture( Material material, Assets::MaterialTextureSlot slot )
{
	const Assets::MaterialEntry &materialEntry = Assets::material( material );
	Assert( slot < Assets::MATERIALTEXTURESLOT_COUNT );
	return materialEntry.textures[slot];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Assets::MeshEntry &Assets::mesh( u32 mesh )
{
	Assert( mesh < CoreAssets::meshCount );
	return CoreAssets::meshes[mesh];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Assets::ModelEntry &Assets::model( Model model )
{
	Assert( model < CoreAssets::modelCount );
	return CoreAssets::models[model];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Assets::SkinEntry &Assets::skin( Skin skin )
{
	Assert( skin < CoreAssets::skinCount );
	return CoreAssets::skins[skin];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Assets::TTFEntry &Assets::ttf( const u32 ttf )
{
	Assert( ttf < CoreAssets::ttfCount );
	return CoreAssets::ttfs[ttf];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Assets::FontEntry &Assets::font( const u32 font )
{
	Assert( font < CoreAssets::fontCount );
	return CoreAssets::fonts[font];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Assets::SoundEntry &Assets::sound( Sound sound )
{
	Assert( sound < CoreAssets::soundCount );
	return CoreAssets::sounds[sound];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Assets::Skeleton2DEntry &Assets::skeleton_2d( Skeleton skeleton2D )
{
	Assert( skeleton2D < CoreAssets::skeleton2DCount );
	return CoreAssets::skeleton2Ds[skeleton2D];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#if 0
const Assets::Skeleton3DEntry &Assets::skeleton_3d( Skeleton3D skeleton3 )
{
	Assert( skeleton3D < CoreAssets::skeleton3DCount );
	return CoreAssets::skeleton3Ds[skeleton3D];
}
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////