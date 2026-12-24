/**
 * @file OpenGLStateMapping.inl
 * @brief Inline implementation of OpenGLStateMapping.hpp.
 */

#pragma once

#include <RHIOpenGL/Types/OpenGLStateMapping.hpp>

/**
 * Public
 */

constexpr Lumen::RHIOpenGL::GLenum
Lumen::RHIOpenGL::MapOpenGLCompareFunction ( const RHI::ERHICompareFunction InFunction ) noexcept
{
    switch ( InFunction )
    {
    case RHI::ERHICompareFunction::Never:
        return GlNever;
    case RHI::ERHICompareFunction::Less:
        return GlLess;
    case RHI::ERHICompareFunction::Equal:
        return GlEqual;
    case RHI::ERHICompareFunction::LessEqual:
        return GlLessEqual;
    case RHI::ERHICompareFunction::Greater:
        return GlGreater;
    case RHI::ERHICompareFunction::NotEqual:
        return GlNotEqual;
    case RHI::ERHICompareFunction::GreaterEqual:
        return GlGreaterEqual;
    case RHI::ERHICompareFunction::Always:
        return GlAlways;
    }
    return GlAlways;
}

/* */

constexpr Lumen::TOptional<Lumen::RHIOpenGL::GLenum>
Lumen::RHIOpenGL::MapOpenGLTopology ( const RHI::ERHIPrimitiveTopology InTopology ) noexcept
{
    switch ( InTopology )
    {
    case RHI::ERHIPrimitiveTopology::PointList:
        return TOptional<GLenum>( GlPoints );
    case RHI::ERHIPrimitiveTopology::LineList:
        return TOptional<GLenum>( GlLines );
    case RHI::ERHIPrimitiveTopology::LineStrip:
        return TOptional<GLenum>( GlLineStrip );
    case RHI::ERHIPrimitiveTopology::TriangleList:
        return TOptional<GLenum>( GlTriangles );
    case RHI::ERHIPrimitiveTopology::TriangleStrip:
        return TOptional<GLenum>( GlTriangleStrip );
    case RHI::ERHIPrimitiveTopology::PatchList:
        return {};
    }
    return {};
}
