/**
 * @file IOpenGLPlatformContext.inl
 * @brief Inline implementation of the OpenGL platform context.
 */

#pragma once

#include <RHIOpenGL/Platform/IOpenGLPlatformContext.hpp>

/**
 * Public
 */

inline Lumen::TExpected<Lumen::UPtr, Lumen::RHI::FRHIError>
Lumen::RHIOpenGL::IOpenGLPlatformContext::CreatePresentContext () noexcept
{
    return MakeUnexpected( MakePresentContextUnsupported() );
}

/* */

inline void Lumen::RHIOpenGL::IOpenGLPlatformContext::DestroyPresentContext ( UPtr LUMEN_UNUSED InContext ) noexcept
{
    /* */
}

/* */

inline Lumen::TExpected<void, Lumen::RHI::FRHIError>
Lumen::RHIOpenGL::IOpenGLPlatformContext::MakePresentContextCurrent ( UPtr, UPtr ) noexcept
{
    return MakeUnexpected( MakePresentContextUnsupported() );
}

/* */

inline Lumen::TExpected<void, Lumen::RHI::FRHIError>
Lumen::RHIOpenGL::IOpenGLPlatformContext::SwapPresentSurface ( UPtr, Int32 ) noexcept
{
    return MakeUnexpected( MakePresentContextUnsupported() );
}

/* */

inline Lumen::RHI::FRHIError Lumen::RHIOpenGL::IOpenGLPlatformContext::MakePresentContextUnsupported () noexcept
{
    return RHI::MakeRHIUnsupported( RHI::ERHIErrorCondition::Presentation,
                                    "This platform does not present from a thread of its own." );
}
