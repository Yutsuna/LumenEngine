/**
 * @file OpenGLFormatMappingTests.cpp
 * @brief Checks the portable-format to GL-4.6 mapping table.
 */

#include <RHI/Types/RHIFormat.hpp>

#include <RHIOpenGL/Types/OpenGLFormatMapping.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace RHIOpenGL
{

    namespace
    {

        LUMEN_TEST( OpenGLFormatMapping, MapsCommonColorAndSrgbFormats )
        {
            const TOptional<FOpenGLFormatMapping> Rgba = MapOpenGLFormat( RHI::ERHIFormat::RGBA8Unorm );
            LUMEN_CHECK( Rgba );
            LUMEN_CHECK_EQ( Rgba->InternalFormat, GlRgba8 );
            LUMEN_CHECK_EQ( Rgba->ExternalFormat, GlRgba );
            LUMEN_CHECK_EQ( Rgba->Type, GlUnsignedByte );

            const TOptional<FOpenGLFormatMapping> Srgb = MapOpenGLFormat( RHI::ERHIFormat::RGBA8Srgb );
            LUMEN_CHECK( Srgb );
            LUMEN_CHECK_EQ( Srgb->InternalFormat, GlSrgb8Alpha8 );
            LUMEN_CHECK_EQ( Srgb->ExternalFormat, GlRgba );
        }

        LUMEN_TEST( OpenGLFormatMapping, PreservesBgraMemoryLayout )
        {
            const TOptional<FOpenGLFormatMapping> Bgra = MapOpenGLFormat( RHI::ERHIFormat::BGRA8Unorm );
            LUMEN_CHECK( Bgra );
            LUMEN_CHECK_EQ( Bgra->InternalFormat, GlRgba8 );
            LUMEN_CHECK_EQ( Bgra->ExternalFormat, 0x80E1U );
            LUMEN_CHECK_EQ( Bgra->Type, GlUnsignedByte );
        }

        LUMEN_TEST( OpenGLFormatMapping, TransfersIntegerFormatsAsIntegers )
        {
            const TOptional<FOpenGLFormatMapping> Rgba32 = MapOpenGLFormat( RHI::ERHIFormat::RGBA32Uint );
            LUMEN_CHECK( Rgba32 );
            LUMEN_CHECK_EQ( Rgba32->InternalFormat, 0x8D70U );
            LUMEN_CHECK_EQ( Rgba32->ExternalFormat, 0x8D99U );
            LUMEN_CHECK_EQ( Rgba32->Type, 0x1405U );

            const TOptional<FOpenGLFormatMapping> Rg8 = MapOpenGLFormat( RHI::ERHIFormat::RG8Sint );
            LUMEN_CHECK( Rg8 );
            LUMEN_CHECK_EQ( Rg8->InternalFormat, 0x8237U );
            LUMEN_CHECK_EQ( Rg8->ExternalFormat, 0x8228U );
            LUMEN_CHECK_EQ( Rg8->Type, 0x1400U );
        }

        LUMEN_TEST( OpenGLFormatMapping, TransfersHalfFloatsAsHalfFloats )
        {
            for ( const RHI::ERHIFormat Format :
                  { RHI::ERHIFormat::R16Float, RHI::ERHIFormat::RG16Float, RHI::ERHIFormat::RGBA16Float } )
            {
                const TOptional<FOpenGLFormatMapping> Mapping = MapOpenGLFormat( Format );
                LUMEN_CHECK( Mapping );
                LUMEN_CHECK_EQ( Mapping->Type, 0x140BU );
            }
        }

        LUMEN_TEST( OpenGLFormatMapping, GivesSrgbBlocksTheirOwnFormats )
        {
            const TOptional<FOpenGLFormatMapping> Bc1 = MapOpenGLFormat( RHI::ERHIFormat::BC1RGBASrgb );
            const TOptional<FOpenGLFormatMapping> Bc3 = MapOpenGLFormat( RHI::ERHIFormat::BC3RGBASrgb );
            LUMEN_CHECK( Bc1 );
            LUMEN_CHECK( Bc3 );
            LUMEN_CHECK_EQ( Bc1->InternalFormat, 0x8C4DU );
            LUMEN_CHECK_EQ( Bc3->InternalFormat, 0x8C4FU );
        }

        LUMEN_TEST( OpenGLFormatMapping, RejectsUnmappedFormatsAndGivesDistinctCompressedFormats )
        {
            LUMEN_CHECK( not MapOpenGLFormat( RHI::ERHIFormat::Unknown ) );
            LUMEN_CHECK( not MapOpenGLFormat( RHI::ERHIFormat::Count ) );
            const TOptional<FOpenGLFormatMapping> Bc7Unorm = MapOpenGLFormat( RHI::ERHIFormat::BC7RGBAUnorm );
            const TOptional<FOpenGLFormatMapping> Bc7Srgb  = MapOpenGLFormat( RHI::ERHIFormat::BC7RGBASrgb );
            LUMEN_CHECK( Bc7Unorm );
            LUMEN_CHECK( Bc7Srgb );
            LUMEN_CHECK_NOT_EQ( Bc7Unorm->InternalFormat, Bc7Srgb->InternalFormat );
        }

    } // namespace

} // namespace RHIOpenGL

} // namespace Lumen
