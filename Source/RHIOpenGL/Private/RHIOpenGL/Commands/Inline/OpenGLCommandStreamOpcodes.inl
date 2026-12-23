/**
 * @file OpenGLCommandStreamOpcodes.inl
 * @brief Implements helpers shared by rendering-payload producers and replay.
 */

#pragma once

#include <RHIOpenGL/Commands/OpenGLCommandStreamOpcodes.hpp>

/**
 * Public
 */

inline Lumen::UInt32 Lumen::RHIOpenGL::GetOpenGLRenderingColorCount ( const FOpenGLRenderingPayload &InDesc ) noexcept
{
    const UInt32 Declared = InDesc.ColorAttachmentCount != 0U ? InDesc.ColorAttachmentCount : InDesc.Count;
    return Declared < MaxOpenGLCommandColorAttachments ? Declared : MaxOpenGLCommandColorAttachments;
}

/* */

inline Lumen::Bool Lumen::RHIOpenGL::IsOpenGLSrgbFormat ( const GLenum InFormat ) noexcept
{
    return InFormat == GlSrgb8Alpha8;
}
