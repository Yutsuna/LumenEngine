/**
 * @file OpenGLCommandReplay.inl
 * @brief Implements typed payload decoding for OpenGL command replay.
 */

#pragma once

#include <RHIOpenGL/Commands/OpenGLCommandReplay.hpp>

/**
 * Public
 */

template <typename FPayload, typename FHandler>
Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayPayload ( const RHI::FRHICommandStream &InStream,
                                                           const USize InIndex,
                                                           const UInt32 InOpcode,
                                                           FReplayState &InState,
                                                           FHandler InHandler ) noexcept
{
    LUMEN_EXPECT( Payload, InStream.ReadPayload<FPayload>( InIndex, InOpcode ) );
    return InHandler( Payload, InState );
}
