/**
 * @file OpenGLCommandReplayDraw.cpp
 * @brief Replays draw and compute dispatch commands.
 */

#include <RHIOpenGL/Commands/OpenGLCommandReplay.hpp>

/**
 * File-local helpers
 */

namespace
{

/**
 * @brief Binds the images of the bound sets when a pipeline, a set or a barrier came since they were last bound.
 */
void BindStaleImageUnits ( Lumen::RHIOpenGL::FReplayState &InOutState ) noexcept
{
    if ( not InOutState.bImageUnitsStale )
    {
        return;
    }
    for ( Lumen::UInt32 Unit = 0U; Unit < InOutState.ImageUnits.size(); ++Unit )
    {
        const Lumen::RHIOpenGL::FImageUnit &Image = InOutState.ImageUnits[Unit];
        if ( Image.Texture != 0U )
        {
            InOutState.Dispatch.BindImageTexture(
                Unit, Image.Texture, 0, Image.bLayered ? Lumen::RHIOpenGL::GLboolean{ 1U } : Lumen::RHIOpenGL::GLboolean{ 0U }, 0,
                Lumen::RHIOpenGL::GlReadWrite, Image.Format );
        }
    }
    InOutState.bImageUnitsStale = false;
}

} // namespace

/**
 * Public
 */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandDraw ( const Lumen::RHIOpenGL::FOpenGLDrawPayload &InPayload,
                                                               Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    BindStaleImageUnits( InState );
    InState.Dispatch.DrawArraysInstancedBaseInstance(
        InState.Topology, static_cast<Lumen::RHIOpenGL::GLint>( InPayload.FirstVertex ),
        static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.VertexCount ),
        static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.InstanceCount ), InPayload.FirstInstance );
    return {};
}

/* */

Lumen::RHI::FRHIExpected
Lumen::RHIOpenGL::ReplayCommandDrawIndexed ( const Lumen::RHIOpenGL::FOpenGLDrawIndexedPayload &InPayload,
                                             Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    BindStaleImageUnits( InState );
    const Lumen::UInt32 ElementSize = InPayload.IndexType == Lumen::RHIOpenGL::GlUnsignedShort ? 2U : 4U;
    const Lumen::UInt64 ByteOffset =
        InState.IndexBufferOffset + ( static_cast<Lumen::UInt64>( InPayload.FirstIndex ) * ElementSize );
    InState.Dispatch.DrawElementsInstancedBaseVertexBaseInstance(
        InState.Topology, static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.IndexCount ), InPayload.IndexType,
        reinterpret_cast<const void *>( static_cast<Lumen::UPtr>( ByteOffset ) ),
        static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.InstanceCount ), InPayload.VertexOffset, InPayload.FirstInstance );
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandDrawIndirect ( const Lumen::RHIOpenGL::FOpenGLIndirectPayload &InPayload,
                                                                       Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    BindStaleImageUnits( InState );
    InState.State.BindBuffer( Lumen::RHIOpenGL::GlDrawIndirectBuffer, InPayload.Buffer );
    InState.Dispatch.MultiDrawArraysIndirect(
        InState.Topology, reinterpret_cast<const void *>( static_cast<Lumen::UPtr>( InPayload.Offset ) ),
        static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.Count ), static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.Stride ) );
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandDispatch ( const Lumen::RHIOpenGL::FOpenGLDispatchPayload &InPayload,
                                                                   Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    BindStaleImageUnits( InState );
    InState.Dispatch.DispatchCompute( InPayload.X, InPayload.Y, InPayload.Z );
    return {};
}

/* */

Lumen::RHI::FRHIExpected
Lumen::RHIOpenGL::ReplayCommandDispatchIndirect ( const Lumen::RHIOpenGL::FOpenGLIndirectPayload &InPayload,
                                                  Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    BindStaleImageUnits( InState );
    InState.State.BindBuffer( Lumen::RHIOpenGL::GlDispatchIndirectBuffer, InPayload.Buffer );
    for ( Lumen::UInt32 Index = 0U; Index < InPayload.Count; ++Index )
    {
        const Lumen::UInt64 Offset = InPayload.Offset + static_cast<Lumen::UInt64>( Index ) * InPayload.Stride;
        InState.Dispatch.DispatchComputeIndirect( static_cast<Lumen::RHIOpenGL::GLintptr>( Offset ) );
    }
    return {};
}
