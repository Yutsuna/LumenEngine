/**
 * @file OpenGLFormatMapping.inl
 * @brief Inline implementation of OpenGLFormatMapping.hpp.
 */

#pragma once

#include <RHIOpenGL/Types/OpenGLFormatMapping.hpp>

/**
 * Public
 */

constexpr Lumen::TOptional<Lumen::RHIOpenGL::FOpenGLFormatMapping>
Lumen::RHIOpenGL::MapOpenGLFormat ( const RHI::ERHIFormat InFormat ) noexcept
{
    using RHI::ERHIFormat;
    using AsOptional = Lumen::TOptional<Lumen::RHIOpenGL::FOpenGLFormatMapping>;

    /**
     * INFO: Integer formats transfer through the *_INTEGER external formats: GL refuses a normalized one for them.
     */

    switch ( InFormat )
    {
    case ERHIFormat::R8Unorm:
        return AsOptional( { .InternalFormat = 0x8229U, .ExternalFormat = 0x1903U, .Type = 0x1401U, .Components = 1 } );

    case ERHIFormat::R8Snorm:
        return AsOptional( { .InternalFormat = 0x8F94U, .ExternalFormat = 0x1903U, .Type = 0x1400U, .Components = 1 } );

    case ERHIFormat::R8Uint:
        return AsOptional( { .InternalFormat = 0x8232U, .ExternalFormat = 0x8D94U, .Type = 0x1401U, .Components = 1 } );

    case ERHIFormat::R8Sint:
        return AsOptional( { .InternalFormat = 0x8231U, .ExternalFormat = 0x8D94U, .Type = 0x1400U, .Components = 1 } );

    case ERHIFormat::RG8Unorm:
        return AsOptional( { .InternalFormat = 0x822BU, .ExternalFormat = 0x8227U, .Type = 0x1401U, .Components = 2 } );

    case ERHIFormat::RG8Snorm:
        return AsOptional( { .InternalFormat = 0x8F95U, .ExternalFormat = 0x8227U, .Type = 0x1400U, .Components = 2 } );

    case ERHIFormat::RG8Uint:
        return AsOptional( { .InternalFormat = 0x8238U, .ExternalFormat = 0x8228U, .Type = 0x1401U, .Components = 2 } );

    case ERHIFormat::RG8Sint:
        return AsOptional( { .InternalFormat = 0x8237U, .ExternalFormat = 0x8228U, .Type = 0x1400U, .Components = 2 } );

    case ERHIFormat::RGBA8Unorm:
        return AsOptional( { .InternalFormat = GlRgba8, .ExternalFormat = GlRgba, .Type = GlUnsignedByte, .Components = 4 } );

    case ERHIFormat::RGBA8Snorm:
        return AsOptional( { .InternalFormat = 0x8F97U, .ExternalFormat = GlRgba, .Type = 0x1400U, .Components = 4 } );

    case ERHIFormat::RGBA8Uint:
        return AsOptional( { .InternalFormat = 0x8D7CU, .ExternalFormat = 0x8D99U, .Type = 0x1401U, .Components = 4 } );

    case ERHIFormat::RGBA8Sint:
        return AsOptional( { .InternalFormat = 0x8D8EU, .ExternalFormat = 0x8D99U, .Type = 0x1400U, .Components = 4 } );

    case ERHIFormat::RGBA8Srgb:
        return AsOptional(
            { .InternalFormat = GlSrgb8Alpha8, .ExternalFormat = GlRgba, .Type = GlUnsignedByte, .Components = 4 } );

    case ERHIFormat::BGRA8Unorm:
        return AsOptional( { .InternalFormat = GlRgba8, .ExternalFormat = 0x80E1U, .Type = GlUnsignedByte, .Components = 4 } );

    case ERHIFormat::BGRA8Srgb:
        return AsOptional(
            { .InternalFormat = GlSrgb8Alpha8, .ExternalFormat = 0x80E1U, .Type = GlUnsignedByte, .Components = 4 } );

    case ERHIFormat::R16Unorm:
        return AsOptional( { .InternalFormat = 0x822AU, .ExternalFormat = 0x1903U, .Type = 0x1403U, .Components = 1 } );

    case ERHIFormat::R16Snorm:
        return AsOptional( { .InternalFormat = 0x8F98U, .ExternalFormat = 0x1903U, .Type = 0x1402U, .Components = 1 } );

    case ERHIFormat::R16Uint:
        return AsOptional( { .InternalFormat = 0x8234U, .ExternalFormat = 0x8D94U, .Type = 0x1403U, .Components = 1 } );

    case ERHIFormat::R16Sint:
        return AsOptional( { .InternalFormat = 0x8233U, .ExternalFormat = 0x8D94U, .Type = 0x1402U, .Components = 1 } );

    case ERHIFormat::R16Float:
        return AsOptional( { .InternalFormat = 0x822DU, .ExternalFormat = 0x1903U, .Type = 0x140BU, .Components = 1 } );

    case ERHIFormat::RG16Unorm:
        return AsOptional( { .InternalFormat = 0x822CU, .ExternalFormat = 0x8227U, .Type = 0x1403U, .Components = 2 } );

    case ERHIFormat::RG16Snorm:
        return AsOptional( { .InternalFormat = 0x8F99U, .ExternalFormat = 0x8227U, .Type = 0x1402U, .Components = 2 } );

    case ERHIFormat::RG16Uint:
        return AsOptional( { .InternalFormat = 0x823AU, .ExternalFormat = 0x8228U, .Type = 0x1403U, .Components = 2 } );

    case ERHIFormat::RG16Sint:
        return AsOptional( { .InternalFormat = 0x8239U, .ExternalFormat = 0x8228U, .Type = 0x1402U, .Components = 2 } );

    case ERHIFormat::RG16Float:
        return AsOptional( { .InternalFormat = 0x822FU, .ExternalFormat = 0x8227U, .Type = 0x140BU, .Components = 2 } );

    case ERHIFormat::RGBA16Unorm:
        return AsOptional( { .InternalFormat = 0x805BU, .ExternalFormat = GlRgba, .Type = 0x1403U, .Components = 4 } );

    case ERHIFormat::RGBA16Snorm:
        return AsOptional( { .InternalFormat = 0x8F9BU, .ExternalFormat = GlRgba, .Type = 0x1402U, .Components = 4 } );

    case ERHIFormat::RGBA16Uint:
        return AsOptional( { .InternalFormat = 0x8D76U, .ExternalFormat = 0x8D99U, .Type = 0x1403U, .Components = 4 } );

    case ERHIFormat::RGBA16Sint:
        return AsOptional( { .InternalFormat = 0x8D88U, .ExternalFormat = 0x8D99U, .Type = 0x1402U, .Components = 4 } );

    case ERHIFormat::RGBA16Float:
        return AsOptional( { .InternalFormat = 0x881AU, .ExternalFormat = GlRgba, .Type = 0x140BU, .Components = 4 } );

    case ERHIFormat::R32Uint:
        return AsOptional( { .InternalFormat = 0x8236U, .ExternalFormat = 0x8D94U, .Type = 0x1405U, .Components = 1 } );

    case ERHIFormat::R32Sint:
        return AsOptional( { .InternalFormat = 0x8235U, .ExternalFormat = 0x8D94U, .Type = 0x1404U, .Components = 1 } );

    case ERHIFormat::R32Float:
        return AsOptional( { .InternalFormat = 0x822EU, .ExternalFormat = 0x1903U, .Type = 0x1406U, .Components = 1 } );

    case ERHIFormat::RG32Uint:
        return AsOptional( { .InternalFormat = 0x823CU, .ExternalFormat = 0x8228U, .Type = 0x1405U, .Components = 2 } );

    case ERHIFormat::RG32Sint:
        return AsOptional( { .InternalFormat = 0x823BU, .ExternalFormat = 0x8228U, .Type = 0x1404U, .Components = 2 } );

    case ERHIFormat::RG32Float:
        return AsOptional( { .InternalFormat = 0x8230U, .ExternalFormat = 0x8227U, .Type = 0x1406U, .Components = 2 } );

    case ERHIFormat::RGB32Uint:
        return AsOptional( { .InternalFormat = 0x8D71U, .ExternalFormat = 0x8D98U, .Type = 0x1405U, .Components = 3 } );

    case ERHIFormat::RGB32Sint:
        return AsOptional( { .InternalFormat = 0x8D83U, .ExternalFormat = 0x8D98U, .Type = 0x1404U, .Components = 3 } );

    case ERHIFormat::RGB32Float:
        return AsOptional( { .InternalFormat = 0x8815U, .ExternalFormat = 0x1907U, .Type = 0x1406U, .Components = 3 } );

    case ERHIFormat::RGBA32Uint:
        return AsOptional( { .InternalFormat = 0x8D70U, .ExternalFormat = 0x8D99U, .Type = 0x1405U, .Components = 4 } );

    case ERHIFormat::RGBA32Sint:
        return AsOptional( { .InternalFormat = 0x8D82U, .ExternalFormat = 0x8D99U, .Type = 0x1404U, .Components = 4 } );

    case ERHIFormat::RGBA32Float:
        return AsOptional( { .InternalFormat = 0x8814U, .ExternalFormat = GlRgba, .Type = 0x1406U, .Components = 4 } );

    case ERHIFormat::D16Unorm:
        return AsOptional( {
            .InternalFormat = 0x81A5U,
            .ExternalFormat = 0x1902U,
            .Type           = 0x1403U,
            .Components     = 1,
            .bCompressed    = false,
            .bDepthStencil  = true,
        } );

    case ERHIFormat::D24UnormS8Uint:
        return AsOptional( {
            .InternalFormat = 0x88F0U,
            .ExternalFormat = 0x84F9U,
            .Type           = 0x84FAU,
            .Components     = 2,
            .bCompressed    = false,
            .bDepthStencil  = true,
        } );

    case ERHIFormat::D32Float:
        return AsOptional( {
            .InternalFormat = 0x8CACU,
            .ExternalFormat = 0x1902U,
            .Type           = 0x1406U,
            .Components     = 1,
            .bCompressed    = false,
            .bDepthStencil  = true,
        } );

    case ERHIFormat::D32FloatS8Uint:
        return AsOptional( {
            .InternalFormat = 0x8CADU,
            .ExternalFormat = 0x84F9U,
            .Type           = 0x8DADU,
            .Components     = 2,
            .bCompressed    = false,
            .bDepthStencil  = true,
        } );

    case ERHIFormat::BC1RGBAUnorm:
        return AsOptional( {
            .InternalFormat = 0x83F1U,
            .ExternalFormat = 0U,
            .Type           = 0U,
            .Components     = 4,
            .bCompressed    = true,
            .bDepthStencil  = false,
        } );

    case ERHIFormat::BC1RGBASrgb:
        return AsOptional( {
            .InternalFormat = 0x8C4DU,
            .ExternalFormat = 0U,
            .Type           = 0U,
            .Components     = 4,
            .bCompressed    = true,
            .bDepthStencil  = false,
        } );

    case ERHIFormat::BC3RGBAUnorm:
        return AsOptional( {
            .InternalFormat = 0x83F3U,
            .ExternalFormat = 0U,
            .Type           = 0U,
            .Components     = 4,
            .bCompressed    = true,
            .bDepthStencil  = false,
        } );

    case ERHIFormat::BC3RGBASrgb:
        return AsOptional( {
            .InternalFormat = 0x8C4FU,
            .ExternalFormat = 0U,
            .Type           = 0U,
            .Components     = 4,
            .bCompressed    = true,
            .bDepthStencil  = false,
        } );

    case ERHIFormat::BC7RGBAUnorm:
        return AsOptional( {
            .InternalFormat = 0x8E8CU,
            .ExternalFormat = 0U,
            .Type           = 0U,
            .Components     = 4,
            .bCompressed    = true,
            .bDepthStencil  = false,
        } );

    case ERHIFormat::BC7RGBASrgb:
        return AsOptional( {
            .InternalFormat = 0x8E8DU,
            .ExternalFormat = 0U,
            .Type           = 0U,
            .Components     = 4,
            .bCompressed    = true,
            .bDepthStencil  = false,
        } );

    default:
        return {};
    }
}
