/**
 * @file OpenGLCommandReplayTransfer.cpp
 * @brief Replays barrier and resource transfer commands.
 */

#include <RHIOpenGL/Commands/OpenGLCommandReplay.hpp>

#include <Core/NonCopyable.hpp>
#include <Core/NonMovable.hpp>

#include <RHI/Types/RHIError.hpp>

#include <Templates/Unexpected.hpp>

/**
 * File-local helpers
 */

namespace
{

constexpr Lumen::RHIOpenGL::GLenum GlUnpackRowLength = 0x0CF2U;
constexpr Lumen::RHIOpenGL::GLenum GlUnpackAlignment = 0x0CF5U;
constexpr Lumen::RHIOpenGL::GLenum GlPackAlignment   = 0x0D05U;

/**
 * INFO: GL's initial row alignment, restored after a transfer that needed byte-packed rows.
 */
constexpr Lumen::RHIOpenGL::GLint GlDefaultAlignment = 4;

[[nodiscard]] Lumen::Bool IsValidBufferTextureCopy ( const Lumen::RHIOpenGL::FOpenGLBufferTextureCopyPayload &InPayload ) noexcept
{
    return InPayload.Buffer != 0U and InPayload.Texture != 0U and InPayload.Width != 0U;
}

/**
 * @class FPixelTransferScope
 * @brief Binds a pixel pack/unpack buffer and restores GL's default row packing on scope exit.
 */
class FPixelTransferScope final : public Lumen::FNonCopyable, public Lumen::FNonMovable
{
public:

    FPixelTransferScope ( Lumen::RHIOpenGL::FReplayState &InState,
                          const Lumen::Bool InbPack,
                          const Lumen::RHIOpenGL::GLuint InBuffer,
                          const Lumen::RHIOpenGL::GLint InRowLength ) noexcept
        : State( InState ), Target( InbPack ? Lumen::RHIOpenGL::GlPixelPackBuffer : Lumen::RHIOpenGL::GlPixelUnpackBuffer ),
          AlignmentName( InbPack ? GlPackAlignment : GlUnpackAlignment ),
          RowLengthName( InbPack ? Lumen::RHIOpenGL::GlPackRowLength : GlUnpackRowLength )
    {
        State.State.BindBuffer( Target, InBuffer );
        /**
         * INFO: The RHI contract packs rows tightly (RowLength pixels); GL's default 4-byte row alignment
         *       would pad rows of 1, 2 or 3 byte formats whose width is not a multiple of 4.
         */
        State.Dispatch.PixelStorei( AlignmentName, 1 );
        State.Dispatch.PixelStorei( RowLengthName, InRowLength );
    }

    ~FPixelTransferScope () noexcept
    {
        State.Dispatch.PixelStorei( RowLengthName, 0 );
        State.Dispatch.PixelStorei( AlignmentName, GlDefaultAlignment );
        State.State.BindBuffer( Target, 0U );
    }

private:

    Lumen::RHIOpenGL::FReplayState &State;
    Lumen::RHIOpenGL::GLenum Target;
    Lumen::RHIOpenGL::GLenum AlignmentName;
    Lumen::RHIOpenGL::GLenum RowLengthName;
};

} // namespace

/**
 * Public
 */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandTransition ( const Lumen::RHIOpenGL::FOpenGLTransitionPayload &InPayload,
                                                                     Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    if ( InPayload.BarrierBits != 0U )
    {
        InState.Dispatch.MemoryBarrier( InPayload.BarrierBits );
        InState.bImageUnitsStale = true;
    }
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandCopyBuffer ( const Lumen::RHIOpenGL::FOpenGLBufferCopyPayload &InPayload,
                                                                     Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    if ( InPayload.Size == 0U or InPayload.Source == 0U or InPayload.Destination == 0U )
    {
        return {};
    }
    InState.Dispatch.CopyNamedBufferSubData( InPayload.Source, InPayload.Destination,
                                             static_cast<Lumen::RHIOpenGL::GLintptr>( InPayload.SourceOffset ),
                                             static_cast<Lumen::RHIOpenGL::GLintptr>( InPayload.DestinationOffset ),
                                             static_cast<Lumen::RHIOpenGL::GLsizeiptr>( InPayload.Size ) );
    return {};
}

/* */

Lumen::RHI::FRHIExpected
Lumen::RHIOpenGL::ReplayCommandCopyTexture ( const Lumen::RHIOpenGL::FOpenGLCopyTexturePayload &InPayload,
                                             Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    if ( InPayload.Source == 0U or InPayload.Destination == 0U or InPayload.Width == 0U )
    {
        return {};
    }
    InState.Dispatch.CopyImageSubData( InPayload.Source, InPayload.SourceTarget, InPayload.SourceLevel, InPayload.SourceX,
                                       InPayload.SourceY, InPayload.SourceZ, InPayload.Destination, InPayload.DestinationTarget,
                                       InPayload.DestinationLevel, InPayload.DestinationX, InPayload.DestinationY,
                                       InPayload.DestinationZ, static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.Width ),
                                       static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.Height ),
                                       static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.Depth == 0U ? 1U : InPayload.Depth ) );
    return {};
}

/* */

Lumen::RHI::FRHIExpected
Lumen::RHIOpenGL::ReplayCommandCopyTextureToBuffer ( const Lumen::RHIOpenGL::FOpenGLBufferTextureCopyPayload &InPayload,
                                                     Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    if ( not IsValidBufferTextureCopy( InPayload ) )
    {
        return {};
    }
    if ( InState.Dispatch.GetTextureImage == nullptr )
    {
        return Lumen::MakeUnexpected( Lumen::RHI::MakeRHIUnsupported( Lumen::RHI::ERHIErrorCondition::Command,
                                                                      "Texture readback entry point is unavailable." ) );
    }
    const Lumen::UInt32 BytesPerPixel     = InPayload.BytesPerPixel != 0U ? InPayload.BytesPerPixel : 4U;
    const Lumen::UInt32 RowPixels         = InPayload.RowLength != 0U ? InPayload.RowLength : InPayload.Width;
    const Lumen::UInt32 Rows              = InPayload.Height != 0U ? InPayload.Height : 1U;
    const Lumen::RHIOpenGL::GLsizei Bytes = static_cast<Lumen::RHIOpenGL::GLsizei>( RowPixels * Rows * BytesPerPixel );
    const FPixelTransferScope TransferScope( InState, true, InPayload.Buffer,
                                             static_cast<Lumen::RHIOpenGL::GLint>( InPayload.RowLength ) );
    InState.Dispatch.GetTextureImage( InPayload.Texture, InPayload.Level, InPayload.Format, InPayload.Type, Bytes,
                                      reinterpret_cast<void *>( static_cast<Lumen::UPtr>( InPayload.BufferOffset ) ) );
    return {};
}

/* */

Lumen::RHI::FRHIExpected
Lumen::RHIOpenGL::ReplayCommandCopyBufferToTexture ( const Lumen::RHIOpenGL::FOpenGLBufferTextureCopyPayload &InPayload,
                                                     Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    if ( not IsValidBufferTextureCopy( InPayload ) )
    {
        return {};
    }
    if ( InPayload.Depth > 1U )
    {
        return Lumen::MakeUnexpected( Lumen::RHI::MakeRHIUnsupported(
            Lumen::RHI::ERHIErrorCondition::Command, "Three-dimensional buffer/texture transfers are unavailable." ) );
    }
    const FPixelTransferScope TransferScope( InState, false, InPayload.Buffer,
                                             static_cast<Lumen::RHIOpenGL::GLint>( InPayload.RowLength ) );
    InState.Dispatch.TextureSubImage2D(
        InPayload.Texture, InPayload.Level, InPayload.X, InPayload.Y, static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.Width ),
        static_cast<Lumen::RHIOpenGL::GLsizei>( InPayload.Height == 0U ? 1U : InPayload.Height ), InPayload.Format,
        InPayload.Type, reinterpret_cast<const void *>( static_cast<Lumen::UPtr>( InPayload.BufferOffset ) ) );
    return {};
}
