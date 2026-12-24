/**
 * @file OpenGLCommandReplayRendering.cpp
 * @brief Replays rendering-scope and fixed-function state commands.
 */

#include <RHIOpenGL/Commands/OpenGLCommandReplay.hpp>

#include <RHI/Pipelines/RHIBlendState.hpp>
#include <RHI/Types/RHIError.hpp>

#include <Algo/Any.hpp>
#include <Memory/Span.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Unexpected.hpp>

#include <cstring>

/**
 * File-local helpers
 */

namespace
{

/** @brief Maps RHI top-left coordinates to GL's bottom-left viewport/scissor origin. */
[[nodiscard]] Lumen::Int32
ToBottomLeft ( const Lumen::UInt32 InFramebufferHeight, const Lumen::Int32 InY, const Lumen::UInt32 InHeight ) noexcept
{
    const Lumen::Int64 Bottom = static_cast<Lumen::Int64>( InFramebufferHeight ) -
                                ( static_cast<Lumen::Int64>( InY ) + static_cast<Lumen::Int64>( InHeight ) );
    return static_cast<Lumen::Int32>( Bottom );
}

/**
 * @brief Clears the depth of the bound framebuffer, and its stencil when the format has one.
 * @details GL applies the write mask of the bound pipeline to a clear, and a load clear fills everything: the mask is
 *          lifted, then put back. The stencil mask is never closed, because no pipeline authors one.
 */
void ClearDepthStencil ( const Lumen::RHIOpenGL::FOpenGLRenderingPayload &InPayload,
                         const Lumen::RHIOpenGL::GLuint InFramebuffer,
                         Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    const Lumen::Bool bAuthored = InState.State.IsDepthWritten();
    InState.State.SetDepthWrite( true );
    if ( Lumen::RHIOpenGL::FOpenGLFramebufferCache::SelectDepthAttachment( InPayload.DepthFormat ) ==
         Lumen::RHIOpenGL::GlDepthStencilAttachment )
    {
        InState.Dispatch.ClearNamedFramebufferfi( InFramebuffer, Lumen::RHIOpenGL::GlDepthStencil, 0, InPayload.ClearDepth,
                                                  InPayload.ClearStencil );
    }
    else
    {
        InState.Dispatch.ClearNamedFramebufferfv( InFramebuffer, Lumen::RHIOpenGL::GlDepth, 0, &InPayload.ClearDepth );
    }
    InState.State.SetDepthWrite( bAuthored );
}

/**
 * @brief Accepts both the compact attachment record and the extended cache descriptor.
 */
[[nodiscard]] Lumen::TExpected<Lumen::RHIOpenGL::FOpenGLRenderingPayload, Lumen::RHI::FRHIError> DecodeRendering (
    const Lumen::RHI::FRHICommandStream &InStream, const Lumen::USize InIndex, const Lumen::UInt32 InOpcode ) noexcept
{
    const auto Full = InStream.ReadPayload<Lumen::RHIOpenGL::FOpenGLRenderingPayload>( InIndex, InOpcode );
    if ( Full )
    {
        return *Full;
    }

    LUMEN_EXPECT( Core, InStream.ReadPayload<Lumen::RHIOpenGL::FOpenGLRenderingCorePayload>( InIndex, InOpcode ) );

    Lumen::RHIOpenGL::FOpenGLRenderingPayload Result;
    Result.Area                 = Core.Area;
    Result.ColorAttachmentCount = Core.ColorAttachmentCount;
    Result.bHasDepthStencil     = Core.bHasDepthStencil;

    for ( Lumen::UInt32 Index = 0U; Index < Lumen::RHIOpenGL::MaxOpenGLCommandColorAttachments; ++Index )
    {
        Result.ColorViews[Index]   = Core.ColorViews[Index];
        Result.ColorFormats[Index] = Core.ColorFormats[Index];
    }

    Result.DepthView   = Core.DepthView;
    Result.DepthFormat = Core.DepthFormat;
    Result.Count       = Core.ColorAttachmentCount;
    return Result;
}

} // namespace

/**
 * Public
 */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandBeginRendering ( const Lumen::RHI::FRHICommandStream &InStream,
                                                                         const Lumen::USize InIndex,
                                                                         const Lumen::UInt32 InOpcode,
                                                                         Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    LUMEN_EXPECT( Decoded, DecodeRendering( InStream, InIndex, InOpcode ) );
    const Lumen::RHIOpenGL::FOpenGLRenderingPayload &Payload = Decoded;

    LUMEN_EXPECT( Fbo, InState.Framebuffers.GetOrCreate( Payload ) );

    const Lumen::RHIOpenGL::GLuint Framebuffer = Fbo;
    InState.CurrentFramebuffer                 = Framebuffer;
    InState.FramebufferHeight                  = Payload.Area.Size.Height;
    InState.bRendering                         = true;

    InState.Dispatch.BindFramebuffer( Lumen::RHIOpenGL::GlDrawFramebuffer, Framebuffer );

    const Lumen::UInt32 ColorCount = GetOpenGLRenderingColorCount( Payload );
    const Lumen::Bool bSrgb =
        Lumen::Algo::AnyOf( Lumen::TSpan<const Lumen::RHIOpenGL::GLenum>( Payload.ColorFormats, ColorCount ),
                            [] ( const Lumen::RHIOpenGL::GLenum InFormat ) noexcept -> Lumen::Bool
    {
        return IsOpenGLSrgbFormat( InFormat );
    } );
    InState.State.SetEnabled( Lumen::RHIOpenGL::GlFramebufferSrgb, bSrgb );
    InState.State.SetEnabled( Lumen::RHIOpenGL::GlMultisample, true );

    const Lumen::Int32 AreaX = Payload.Area.Position.X;
    const Lumen::Int32 AreaY = ToBottomLeft( Payload.Area.Size.Height, Payload.Area.Position.Y, Payload.Area.Size.Height );
    const Lumen::RHIOpenGL::GLsizei AreaWidth  = static_cast<Lumen::RHIOpenGL::GLsizei>( Payload.Area.Size.Width );
    const Lumen::RHIOpenGL::GLsizei AreaHeight = static_cast<Lumen::RHIOpenGL::GLsizei>( Payload.Area.Size.Height );

    InState.State.SetViewport( AreaX, AreaY, AreaWidth, AreaHeight );
    InState.State.SetDepthRange( 0.0F, 1.0F );
    InState.State.SetScissor( false, AreaX, AreaY, AreaWidth, AreaHeight );

    if ( Payload.bClearColor or Payload.bClearDepthStencil )
    {
        InState.State.SetScissor( true, AreaX, AreaY, AreaWidth, AreaHeight );
        if ( Payload.bClearColor )
        {
            for ( Lumen::UInt32 Index = 0U; Index < ColorCount; ++Index )
            {
                /**
                 * INFO: A load clear fills every channel, but GL applies the write mask of the bound pipeline to it:
                 *       the mask is lifted for the clear, then put back for the draws to come.
                 */
                const Lumen::RHI::FRHIBlendAttachmentState Authored = InState.State.GetBlend( Index );
                Lumen::RHI::FRHIBlendAttachmentState Unmasked       = Authored;
                Unmasked.WriteMask                                  = Lumen::RHI::FRHIBlendAttachmentState{}.WriteMask;

                InState.State.SetBlend( Index, Unmasked );
                InState.Dispatch.ClearNamedFramebufferfv( Framebuffer, GlColor, static_cast<Lumen::RHIOpenGL::GLint>( Index ),
                                                          Payload.ClearColor );
                InState.State.SetBlend( Index, Authored );
            }
        }
        if ( Payload.bClearDepthStencil )
        {
            ClearDepthStencil( Payload, Framebuffer, InState );
        }
        InState.State.SetScissor( false, AreaX, AreaY, AreaWidth, AreaHeight );
    }
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandEndRendering ( const Lumen::RHI::FRHICommandStream &InStream,
                                                                       const Lumen::USize InIndex,
                                                                       const Lumen::UInt32 InOpcode,
                                                                       Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    LUMEN_EXPECT( View, InStream.Read( InIndex ) );
    if ( View.Opcode != InOpcode )
    {
        return Lumen::MakeUnexpected(
            Lumen::RHI::MakeRHICorrupted( Lumen::RHI::ERHIErrorCondition::Command, "EndRendering opcode mismatch." ) );
    }

    Lumen::RHIOpenGL::FOpenGLEndRenderingPayload Payload;
    if ( View.Payload.size() >= sizeof( Payload ) )
    {
        std::memcpy( &Payload, View.Payload.data(), sizeof( Payload ) );
    }

    const Lumen::RHIOpenGL::GLuint Framebuffer = Payload.Framebuffer != 0U ? Payload.Framebuffer : InState.CurrentFramebuffer;
    if ( Framebuffer != 0U )
    {
        InState.Framebuffers.NotifyEndRendering( Framebuffer, Payload.bInvalidate );
    }
    InState.State.SetEnabled( Lumen::RHIOpenGL::GlFramebufferSrgb, false );
    InState.State.SetEnabled( Lumen::RHIOpenGL::GlMultisample, false );
    InState.CurrentFramebuffer = 0U;
    InState.FramebufferHeight  = 0U;
    InState.bRendering         = false;
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandSetViewport ( const Lumen::RHIOpenGL::FOpenGLViewportPayload &InPayload,
                                                                      Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    InState.State.SetViewport( static_cast<Lumen::Int32>( InPayload.X ),
                               ToBottomLeft( InState.FramebufferHeight, static_cast<Lumen::Int32>( InPayload.Y ),
                                             static_cast<Lumen::UInt32>( InPayload.Height ) ),
                               static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.Width ),
                               static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.Height ) );
    InState.State.SetDepthRange( InPayload.MinDepth, InPayload.MaxDepth );
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandSetScissor ( const Lumen::RHIOpenGL::FOpenGLScissorPayload &InPayload,
                                                                     Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    InState.State.SetScissor( true, InPayload.X, ToBottomLeft( InState.FramebufferHeight, InPayload.Y, InPayload.Height ),
                              static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.Width ),
                              static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.Height ) );
    return {};
}

/* */

Lumen::RHI::FRHIExpected
Lumen::RHIOpenGL::ReplayCommandSetBlendConstants ( const Lumen::RHIOpenGL::FOpenGLFloat4Payload &InPayload,
                                                   Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    if ( InState.Dispatch.BlendColor != nullptr )
    {
        InState.Dispatch.BlendColor( InPayload.Values[0], InPayload.Values[1], InPayload.Values[2], InPayload.Values[3] );
    }
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandSetDepthBias ( const Lumen::RHIOpenGL::FOpenGLDepthBiasPayload &InPayload,
                                                                       Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    InState.State.SetDepthBias( InPayload.Constant, InPayload.Slope );
    return {};
}

/* */

Lumen::RHI::FRHIExpected
Lumen::RHIOpenGL::ReplayCommandSetStencilReference ( const Lumen::RHIOpenGL::FOpenGLUIntPayload &InPayload,
                                                     Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    InState.State.SetStencilReference( InPayload.Value );
    return {};
}
