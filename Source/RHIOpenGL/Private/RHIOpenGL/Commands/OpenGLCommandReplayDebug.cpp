/**
 * @file OpenGLCommandReplayDebug.cpp
 * @brief Replays debug-region commands.
 */

#include <RHIOpenGL/Commands/OpenGLCommandReplay.hpp>

#include <RHI/Debug/RHIDebugMessage.hpp>

#include <String/StringView.hpp>

#include <Templates/Expected.hpp>

#include <cstring>

/**
 * Public
 */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandBeginDebugRegion ( const Lumen::RHI::FRHICommandStream &InStream,
                                                                           const Lumen::USize InIndex,
                                                                           Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    LUMEN_EXPECT( View, InStream.Read( InIndex ) );

    if ( View.Payload.size() >= sizeof( Lumen::RHIOpenGL::FOpenGLDebugRegionPayload ) )
    {
        Lumen::RHIOpenGL::FOpenGLDebugRegionPayload Header{};
        std::memcpy( &Header, View.Payload.data(), sizeof( Header ) );
        const Lumen::USize NameLength = static_cast<Lumen::USize>( Header.Length );

        if ( View.Payload.size() >= sizeof( Header ) + NameLength )
        {
            const Lumen::FStringView Label( reinterpret_cast<const Lumen::AnsiChar *>( View.Payload.data() + sizeof( Header ) ),
                                            NameLength );

            InState.Context.GetExecutor()->EmitDebugMessage( Lumen::RHI::FRHIDebugMessage(
                Lumen::RHI::ERHIDebugSeverity::Info, Lumen::RHI::ERHIDebugCategory::General, 0U, Label ) );

            if ( InState.Dispatch.DebugMessagePushGroup != nullptr )
            {
                Lumen::AnsiChar Name[128]     = {};
                const Lumen::USize CopyLength = NameLength < 127U ? NameLength : 127U;
                std::memcpy( Name, View.Payload.data() + sizeof( Header ), CopyLength );
                InState.Dispatch.DebugMessagePushGroup( 0x8245U, 0U, static_cast<Lumen::RHIOpenGL::GLsizei>( CopyLength ), Name );
                ++InState.DebugGroupDepth;
            }
        }
    }
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandEndDebugRegion ( const Lumen::RHI::FRHICommandStream &InStream,
                                                                         const Lumen::USize InIndex,
                                                                         Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    LUMEN_TRY( InStream.Read( InIndex ) );

    if ( InState.DebugGroupDepth != 0U and InState.Dispatch.DebugMessagePopGroup != nullptr )
    {
        InState.Dispatch.DebugMessagePopGroup();
        --InState.DebugGroupDepth;
    }
    return {};
}
