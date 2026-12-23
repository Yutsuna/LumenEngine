/**
 * @file OpenGLPresentThread.cpp
 * @brief Implements the presentation of images from a thread of its own.
 */

#include <RHIOpenGL/Presentation/OpenGLPresentThread.hpp>

#include <Algo/Any.hpp>

#include <HAL/LockGuard.hpp>
#include <HAL/PlatformTime.hpp>

#include <Templates/Unexpected.hpp>

/**
 * Private
 */

namespace
{

/** @brief Longest wait for an image to be shown before the display is reported as stuck. */
constexpr Lumen::Float64 ReleaseTimeoutSeconds = 5.0;

/** @brief Pause between two polls of the copy of an image. It is short work, and usually over before the swap returns. */
constexpr Lumen::Float64 CopyPollSeconds = 0.0002;

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::TSharedPtr<Lumen::RHIOpenGL::FOpenGLPresentThread>, Lumen::RHI::FRHIError>
Lumen::RHIOpenGL::FOpenGLPresentThread::Create ( TSharedRef<FOpenGLContext> InContext, const UPtr InSurface ) noexcept
{
    TExpected<UPtr, RHI::FRHIError> PresentContext =
        MakeUnexpected( RHI::MakeRHIBackendFailure( RHI::ERHIErrorCondition::Presentation, "Context creation did not run." ) );
    LUMEN_TRY( InContext->ExecuteOnGLThread( [&InContext, &PresentContext] () noexcept
    {
        PresentContext = InContext->GetNativeContext().CreatePresentContext();
    } ) );
    LUMEN_TRY( PresentContext );
    TSharedPtr<FOpenGLPresentThread> Result(
        MakeShared<FOpenGLPresentThread>( static_cast<TSharedRef<FOpenGLContext> &&>( InContext ), InSurface, *PresentContext ) );
    if ( not Result->Thread.IsJoinable() )
    {
        return MakeUnexpected(
            RHI::MakeRHIBackendFailure( RHI::ERHIErrorCondition::Presentation, "Unable to start the presentation thread." ) );
    }
    return Result;
}

/* */

Lumen::RHIOpenGL::FOpenGLPresentThread::FOpenGLPresentThread ( TSharedRef<FOpenGLContext> InContext,
                                                               const UPtr InSurface,
                                                               const UPtr InPresentContext ) noexcept
    : Context( static_cast<TSharedRef<FOpenGLContext> &&>( InContext ) ), Surface( InSurface ),
      PresentContext( InPresentContext ), Thread( [this] ( const FStopToken InStopToken ) noexcept
{
    Run( InStopToken );
} )
{
    /* */
}

/* */

Lumen::RHIOpenGL::FOpenGLPresentThread::~FOpenGLPresentThread () noexcept
{
    {
        const HAL::TLockGuard<HAL::FPlatformMutex> Lock( Mutex );
        static_cast<void>( Thread.RequestStop() );
    }
    Changed.NotifyAll();
    Thread.Join();
    static_cast<void>( Context->ExecuteOnGLThread( [this] () noexcept
    {
        Context->GetNativeContext().DestroyPresentContext( PresentContext );
    } ) );
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLPresentThread::Post ( const FOpenGLPresentRequest &InRequest ) noexcept
{
    {
        const HAL::TLockGuard<HAL::FPlatformMutex> Lock( Mutex );
        LUMEN_TRY( TakeFailure() );
        Requests.push_back( InRequest );
    }
    Changed.NotifyAll();
    return {};
}

/* */

Lumen::Bool Lumen::RHIOpenGL::FOpenGLPresentThread::IsQueued ( const GLuint InTexture ) const noexcept
{
    const HAL::TLockGuard<HAL::FPlatformMutex> Lock( Mutex );
    return Algo::AnyOf( Requests, [InTexture] ( const FOpenGLPresentRequest &InRequest ) noexcept -> Bool
    {
        return InRequest.Texture == InTexture;
    } );
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLPresentThread::WaitForRelease () noexcept
{
    USize Count = 0ULL;
    {
        const HAL::TLockGuard<HAL::FPlatformMutex> Lock( Mutex );
        Count = Requests.size();
    }
    return WaitForCount( Count > 0ULL ? Count - 1ULL : 0ULL );
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLPresentThread::WaitIdle () noexcept
{
    return WaitForCount( 0ULL );
}

/**
 * Private
 */

void Lumen::RHIOpenGL::FOpenGLPresentThread::Run ( const FStopToken &InStopToken ) noexcept
{
    /**
     * INFO: The entry points loaded for the executor's context serve this one too: WGL and EGL guarantee it for contexts
     *       of the same driver and format, and the two share their objects.
     */

    const FGLDispatchTable &Dispatch = Context->GetDispatch();
    const RHI::FRHIExpected Current  = Context->GetNativeContext().MakePresentContextCurrent( PresentContext, Surface );
    GLuint Framebuffer               = 0U;
    if ( Current )
    {
        Dispatch.CreateFramebuffers( 1, &Framebuffer );
        Dispatch.Disable( GlFramebufferSrgb );
        Dispatch.DrawBuffer( GlBack );
    }

    for ( ;; )
    {
        FOpenGLPresentRequest Request;
        {
            HAL::TUniqueLock Lock( Mutex );
            Changed.Wait( Lock, [this, &InStopToken] () noexcept -> Bool
            {
                return not Requests.empty() or InStopToken.StopRequested();
            } );
            if ( Requests.empty() )
            {
                break;
            }
            Request = Requests.front();
        }

        const RHI::FRHIExpected Shown = Current ? Show( Request, Framebuffer ) : Current;
        {
            const HAL::TLockGuard<HAL::FPlatformMutex> Lock( Mutex );
            Requests.erase( Requests.begin() );
            if ( not Shown and not Failure )
            {
                Failure.Emplace( Shown.Error() );
            }
        }
        Changed.NotifyAll();
    }

    if ( Current )
    {
        Dispatch.DeleteFramebuffers( 1, &Framebuffer );
        static_cast<void>( Context->GetNativeContext().MakePresentContextCurrent( 0U, 0U ) );
    }
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLPresentThread::Show ( const FOpenGLPresentRequest &InRequest,
                                                                        const GLuint InFramebuffer ) noexcept
{
    const FGLDispatchTable &Dispatch = Context->GetDispatch();
    const GLint Width                = static_cast<GLint>( InRequest.Extent.Width );
    const GLint Height               = static_cast<GLint>( InRequest.Extent.Height );

    /**
     * INFO: The wait happens on the GPU: this thread queues the copy and the swap at once. Attaching the texture again
     *       is what makes the contents drawn in the other context visible here.
     */

    static_cast<void>( Dispatch.GetError() );
    Dispatch.WaitSync( InRequest.Drawn, 0U, GlTimeoutIgnored );
    Dispatch.DeleteSync( InRequest.Drawn );
    Dispatch.NamedFramebufferTexture( InFramebuffer, GlColorAttachment0, InRequest.Texture, 0 );
    Dispatch.NamedFramebufferReadBuffer( InFramebuffer, GlColorAttachment0 );
    Dispatch.BindFramebuffer( GlReadFramebuffer, InFramebuffer );
    Dispatch.BindFramebuffer( GlDrawFramebuffer, 0U );
    Dispatch.BlitFramebuffer( 0, 0, Width, Height, 0, 0, Width, Height, GlColorBufferBit, GlNearest );

    GLsync Copied = Dispatch.FenceSync( GlSyncGpuCommandsComplete, 0U );
    if ( Dispatch.GetError() != GlNoError )
    {
        Dispatch.DeleteSync( Copied );
        return MakeUnexpected( RHI::MakeRHIBackendFailure( RHI::ERHIErrorCondition::Presentation,
                                                           "OpenGL failed to copy the image to the native window." ) );
    }

    const RHI::FRHIExpected Swapped = Context->GetNativeContext().SwapPresentSurface( Surface, InRequest.SwapInterval );

    /**
     * INFO: The executor may draw to the image as soon as it is released: the copy must be over by then.
     */

    while ( Dispatch.ClientWaitSync( Copied, GlSyncFlushCommandsBit, 0ULL ) == GlSyncTimeoutExpired )
    {
        HAL::FPlatformTime::Sleep( CopyPollSeconds );
    }
    Dispatch.DeleteSync( Copied );
    return Swapped;
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLPresentThread::WaitForCount ( const USize InCount ) noexcept
{
    HAL::TUniqueLock Lock( Mutex );
    const Bool bReached = Changed.WaitFor( Lock, ReleaseTimeoutSeconds, [this, InCount] () noexcept -> Bool
    {
        return Requests.size() <= InCount;
    } );

    LUMEN_TRY( TakeFailure() );

    if ( not bReached )
    {
        return MakeUnexpected(
            RHI::MakeRHITimeout( RHI::ERHIErrorCondition::Presentation, "The display did not take the image." ) );
    }
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLPresentThread::TakeFailure () noexcept
{
    if ( not Failure )
    {
        return {};
    }

    RHI::FRHIError Error = static_cast<RHI::FRHIError &&>( *Failure );
    Failure.Reset();
    return MakeUnexpected( static_cast<RHI::FRHIError &&>( Error ) );
}
