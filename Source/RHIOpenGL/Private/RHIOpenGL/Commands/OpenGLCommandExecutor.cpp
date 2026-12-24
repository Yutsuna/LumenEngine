/**
 * @file OpenGLCommandExecutor.cpp
 * @brief Implements command-stream replay orchestration on the GL executor.
 */

#include <RHIOpenGL/Commands/OpenGLCommandExecutor.hpp>

#include <RHIOpenGL/Commands/OpenGLCommandReplay.hpp>

#include <Memory/SharedPtr.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Unexpected.hpp>

/**
 * File-local helpers
 */

namespace
{

/**
 * @brief Creates the persistent uniform buffer and vertex array bound during replay.
 */
void CreateReplayObjects ( const Lumen::RHIOpenGL::FGLDispatchTable &InDispatch,
                           Lumen::RHIOpenGL::FOpenGLStateCache &InState,
                           Lumen::RHIOpenGL::GLuint &OutBuffer,
                           Lumen::RHIOpenGL::GLuint &OutVertexArray ) noexcept
{
    if ( InDispatch.CreateBuffers != nullptr )
    {
        InDispatch.CreateBuffers( 1, &OutBuffer );
        if ( OutBuffer != 0U and InDispatch.NamedBufferStorage != nullptr )
        {
            InDispatch.NamedBufferStorage( OutBuffer, static_cast<Lumen::RHIOpenGL::GLsizeiptr>( 64LL * 1024LL ), nullptr,
                                           Lumen::RHIOpenGL::GlDynamicStorageBit );
            InState.BindBufferBase( Lumen::RHIOpenGL::GlUniformBuffer, 0U, OutBuffer );
        }
    }
    if ( InDispatch.CreateVertexArrays != nullptr )
    {
        InDispatch.CreateVertexArrays( 1, &OutVertexArray );
        if ( OutVertexArray != 0U )
        {
            InState.BindVertexArray( OutVertexArray );
        }
    }
}

/**
 * @brief Deletes whichever persistent replay objects were created.
 */
void DestroyReplayObjects ( const Lumen::RHIOpenGL::FGLDispatchTable &InDispatch,
                            const Lumen::RHIOpenGL::GLuint InBuffer,
                            const Lumen::RHIOpenGL::GLuint InVertexArray ) noexcept
{
    if ( InBuffer != 0U and InDispatch.DeleteBuffers != nullptr )
    {
        InDispatch.DeleteBuffers( 1, &InBuffer );
    }
    if ( InVertexArray != 0U and InDispatch.DeleteVertexArrays != nullptr )
    {
        InDispatch.DeleteVertexArrays( 1, &InVertexArray );
    }
}

/**
 * @brief Replays every command in the stream, stopping at the first failure.
 */
Lumen::RHI::FRHIExpected ReplayCommands ( const Lumen::RHI::FRHICommandStream &InStream,
                                          Lumen::RHIOpenGL::FReplayState &InState ) noexcept
{
    const Lumen::USize CommandCount = InStream.GetCommandCount();
    for ( Lumen::USize Index = 0U; Index < CommandCount; ++Index )
    {
        const auto View = InStream.Read( Index );
        if ( not View )
        {
            return Lumen::MakeUnexpected( View.Error() );
        }
        const Lumen::RHI::FRHIExpected Replayed = Lumen::RHIOpenGL::ReplayCommand( *View, InStream, Index, InState );
        if ( not Replayed )
        {
            return Lumen::MakeUnexpected( Replayed.Error() );
        }
        if ( InState.Dispatch.GetError() != Lumen::RHIOpenGL::GlNoError )
        {
            return Lumen::MakeUnexpected( Lumen::RHI::FRHIError( Lumen::RHI::ERHIErrorCode::BackendFailure,
                                                                 Lumen::RHI::ERHIErrorCondition::Command,
                                                                 "OpenGL reported an error while replaying a command." ) );
        }
    }
    return {};
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHIOpenGL::FOpenGLCommandExecutor>, Lumen::RHI::FRHIError>
Lumen::RHIOpenGL::FOpenGLCommandExecutor::Create ( TSharedRef<FOpenGLDeviceContext> InContext ) noexcept
{
    TSharedRef<FOpenGLCommandExecutor> Executor =
        MakeShared<FOpenGLCommandExecutor>( static_cast<TSharedRef<FOpenGLDeviceContext> &&>( InContext ) );

    const FGLDispatchTable &Dispatch = Executor->Context->GetDispatch();
    FOpenGLStateCache *State         = Executor->StateCache.Get();
    GLuint Buffer                    = 0U;
    GLuint VertexArray               = 0U;

    const RHI::FRHIExpected Created =
        Executor->Context->GetExecutor()->ExecuteOnGLThread( [&Dispatch, State, &Buffer, &VertexArray] () noexcept
    {
        CreateReplayObjects( Dispatch, *State, Buffer, VertexArray );
    } );

    LUMEN_TRY( Created );
    if ( Buffer == 0U or VertexArray == 0U )
    {
        if ( Buffer != 0U or VertexArray != 0U )
        {
            ( void )Executor->Context->GetExecutor()->ExecuteOnGLThread( [&Dispatch, Buffer, VertexArray] () noexcept
            {
                DestroyReplayObjects( Dispatch, Buffer, VertexArray );
            } );
        }
        return MakeUnexpected(
            RHI::MakeRHIBackendFailure( RHI::ERHIErrorCondition::Memory, "OpenGL could not allocate replay state buffers." ) );
    }

    Executor->VertexArray           = VertexArray;
    Executor->InlineConstantsBuffer = Buffer;
    return Executor;
}

/* */

Lumen::RHIOpenGL::FOpenGLCommandExecutor::FOpenGLCommandExecutor ( TSharedRef<FOpenGLDeviceContext> InContext ) noexcept
    : Context( static_cast<TSharedRef<FOpenGLDeviceContext> &&>( InContext ) ),
      StateCache( MakeShared<FOpenGLStateCache>( Context->GetDispatch() ) ),
      FramebufferCache( MakeShared<FOpenGLFramebufferCache>( Context ) )
{
    /* */
}

/* */

Lumen::RHIOpenGL::FOpenGLCommandExecutor::~FOpenGLCommandExecutor () noexcept
{
    if ( VertexArray == 0U and InlineConstantsBuffer == 0U )
    {
        return;
    }

    const RHI::FRHITimelineValue Required     = Context->GetExecutor()->GetCompletedTimeline();
    const TSharedRef<FOpenGLContext> Executor = Context->GetExecutor();
    const FGLDispatchTable *Dispatch          = &Context->GetDispatch();
    const GLuint NativeBuffer                 = InlineConstantsBuffer;
    const GLuint NativeVertexArray            = VertexArray;

    ( void )Context->GetExecutor()->DeferRelease( Required, [Executor, Dispatch, NativeBuffer, NativeVertexArray] () noexcept
    {
        ( void )Executor->ExecuteOnGLThread( [Dispatch, NativeBuffer, NativeVertexArray] () noexcept
        {
            DestroyReplayObjects( *Dispatch, NativeBuffer, NativeVertexArray );
        } );
    } );
}

/* */

Lumen::RHI::FRHIExpected
Lumen::RHIOpenGL::FOpenGLCommandExecutor::Execute ( const RHI::FRHICommandStream &InStream,
                                                    const TVector<TSharedPtr<RHI::IRHIQueryPool>> &InQueryPools,
                                                    RHI::FRHITimelineValue InCompletion ) noexcept
{
    FReplayState Replay = {
        .Dispatch              = Context->GetDispatch(),
        .Context               = *Context,
        .State                 = *StateCache,
        .Framebuffers          = *FramebufferCache,
        .QueryPools            = InQueryPools,
        .Completion            = InCompletion,
        .VertexArray           = VertexArray,
        .InlineConstantsBuffer = InlineConstantsBuffer,
    };
    RHI::FRHIExpected ReplayResult;

    const RHI::FRHIExpected Posted = Context->GetExecutor()->ExecuteOnGLThread( [&InStream, &Replay, &ReplayResult] () noexcept
    {
        Replay.State.ForgetBindings();
        ReplayResult = ReplayCommands( InStream, Replay );
    } );

    LUMEN_TRY( Posted );
    LUMEN_TRY( ReplayResult );
    return {};
}
