/**
 * @file OpenGLContext.cpp
 * @brief Implements the GL executor, fence-driven submission scheduler and debug bridge.
 */

#include <RHIOpenGL/Device/OpenGLContext.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>

#include <HAL/LockGuard.hpp>
#include <HAL/PlatformTime.hpp>

#include <String/StringView.hpp>

#include <RHI/Types/RHIError.hpp>

#include <RHIOpenGL/Device/OpenGLFenceStatus.hpp>
#include <RHIOpenGL/Loader/GLLoader.hpp>
#include <RHIOpenGL/Synchronization/OpenGLSemaphore.hpp>

#include <Templates/Optional.hpp>

/**
 * File-local helpers
 */

namespace
{

/** @brief Pause between two polls of the active fences while they are not expected to signal yet. */
constexpr Lumen::Float64 FencePollSeconds = 0.0005;
/** @brief Share of the duration of the last submissions the worker sleeps through before it polls closely. */
constexpr Lumen::Float64 FenceSleepShare = 0.75;

/* */

struct FTaskLatch
{
    Lumen::HAL::FPlatformMutex Mutex;
    Lumen::FConditionVariable Done;
    Lumen::Bool bFinished = false;
};

/* */

/** @brief KHR_debug thunk: copies the native message; never re-enters GL or RHI. */
void DebugMessageThunk ( Lumen::RHIOpenGL::GLenum InSource,
                         Lumen::RHIOpenGL::GLenum InType,
                         Lumen::RHIOpenGL::GLuint InCode,
                         Lumen::RHIOpenGL::GLenum InSeverity,
                         Lumen::RHIOpenGL::GLsizei InLength,
                         const Lumen::AnsiChar *InText,
                         const void *InUserParam ) noexcept
{
    const Lumen::RHIOpenGL::FOpenGLContext *Context = static_cast<const Lumen::RHIOpenGL::FOpenGLContext *>( InUserParam );
    if ( Context != nullptr )
    {
        Context->NotifyDebugMessage( InSource, InType, InSeverity, static_cast<Lumen::UInt32>( InCode ), InLength, InText );
    }
}

/* */

inline Lumen::RHI::ERHIDebugSeverity MapDebugSeverity ( const Lumen::RHIOpenGL::GLenum InSeverity ) noexcept
{
    using Lumen::RHI::ERHIDebugSeverity;
    switch ( InSeverity )
    {
    case Lumen::RHIOpenGL::GlDebugSeverityHigh:
        return ERHIDebugSeverity::Error;
    case Lumen::RHIOpenGL::GlDebugSeverityMedium:
        return ERHIDebugSeverity::Warning;
    default:
        return ERHIDebugSeverity::Info;
    }
}

/* */

/* */

/** @brief Test seam state; see FOpenGLContext::SetForcedInitFailureForTests. */
Lumen::TAtomic<Lumen::Bool> GForceInitFailure{ false };

/* */

/** @brief Terminal error for work abandoned by a graphics reset. */
inline Lumen::RHI::FRHIError MakeLossAbandonError () noexcept
{
    return Lumen::RHI::MakeRHIDeviceLost( Lumen::RHI::ERHIErrorCondition::Queue,
                                          "OpenGL submission was abandoned after device loss." );
}

/* */

/** @brief Terminal error for work abandoned by executor shutdown. */
inline Lumen::RHI::FRHIError MakeStopAbandonError () noexcept
{
    return Lumen::RHI::MakeRHIDeviceLost( Lumen::RHI::ERHIErrorCondition::Queue,
                                          "OpenGL submission was abandoned after executor stop." );
}

/* */

/** @brief Terminal error for work abandoned by a clean device closure. */
inline Lumen::RHI::FRHIError MakeCloseAbandonError () noexcept
{
    return { Lumen::RHI::ERHIErrorCode::DeviceClosed, Lumen::RHI::ERHIErrorCondition::Queue,
             "OpenGL submission was abandoned after device closure." };
}

} // namespace

/**
 * Public
 */

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHIOpenGL::FOpenGLContext>, Lumen::RHI::FRHIError>
Lumen::RHIOpenGL::FOpenGLContext::Create ( const Bool bEnableDebug, const FOpenGLNativeWindowDesc *InNativeWindow ) noexcept
{
    TSharedRef<FOpenGLContext> Context = MakeShared<FOpenGLContext>( bEnableDebug, InNativeWindow );
    LUMEN_TRY( Context->Start() );
    return Context;
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::SetForcedInitFailureForTests ( const Bool bForce ) noexcept
{
    GForceInitFailure.store( bForce );
}

/* */

Lumen::RHIOpenGL::FOpenGLContext::~FOpenGLContext () noexcept
{
    Shutdown();
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::Shutdown () noexcept
{
    /* One atomic transition claims the stop: a concurrent caller returns at once, and
     * InvokeOnGLThread starts rejecting new work before any task is posted. */
    if ( bStopping.exchange( true ) )
    {
        return;
    }

    if ( WorkerThread.IsJoinable() and IsExecutorThread() )
    {
        /* A self-destruction cannot post and wait for a task on its own worker. */
        DeferredReleases.Shutdown();
    }
    else if ( WorkerThread.IsJoinable() )
    {
        /* The gate is already closed; the internal path still lets the worker retire GL handles. */
        ( void )PostTaskAndWait( [this] () noexcept
        {
            DeferredReleases.Shutdown();
        }, true );
    }

    ( void )WorkerThread.RequestStop();
    Wake.NotifyAll();

    /* A self-destruction cannot join its own worker; the loop exits after the task. */
    if ( WorkerThread.IsJoinable() and not IsExecutorThread() )
    {
        WorkerThread.Join();
    }
}

/* */

const Lumen::RHIOpenGL::FGLDispatchTable &Lumen::RHIOpenGL::FOpenGLContext::GetDispatch () const noexcept
{
    return Dispatch;
}

/* */

Lumen::RHIOpenGL::IOpenGLPlatformContext &Lumen::RHIOpenGL::FOpenGLContext::GetNativeContext () noexcept
{
    return NativeContext;
}

/* */

Lumen::RHI::FRHITimelineValue Lumen::RHIOpenGL::FOpenGLContext::GetCompletedTimeline () const noexcept
{
    return RHI::FRHITimelineValue{ CompletedTimeline.load() };
}

/* */

Lumen::RHIOpenGL::FOpenGLWaitState *Lumen::RHIOpenGL::FOpenGLContext::GetWaitState () noexcept
{
    return &WaitState;
}

/* */

Lumen::Bool Lumen::RHIOpenGL::FOpenGLContext::IsExecutorThread () const noexcept
{
    return ExecutorThreadId.load() == FThread::GetCurrentId();
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLContext::ExecuteOnGLThread ( TFunction<void()> InTask ) noexcept
{
    if ( IsExecutorThread() )
    {
        InTask();
        return {};
    }
    return InvokeOnGLThread( static_cast<TFunction<void()> &&>( InTask ) );
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLContext::InvokeOnGLThread ( TFunction<void()> InTask ) noexcept
{
    LUMEN_ASSERT( not IsExecutorThread() );
    return PostTaskAndWait( static_cast<TFunction<void()> &&>( InTask ), false );
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLContext::PostTaskAndWait ( TFunction<void()> InTask,
                                                                             const Bool bAllowWhileStopping ) noexcept
{
    TSharedRef<FTaskLatch> Latch = Lumen::MakeShared<FTaskLatch>();
    {
        HAL::TLockGuard Lock( QueueMutex );
        /**
         * INFO: The gate check and the enqueue share QueueMutex, so no accepted task can be
         *       stranded by the worker's exit check. The gate itself is claimed atomically before
         *       the drain is posted, or by Start() when initialization fails.
         */
        if ( not bAllowWhileStopping and bStopping.load() )
        {
            return MakeUnexpected(
                RHI::MakeRHIDeviceLost( RHI::ERHIErrorCondition::Device, "OpenGL executor is stopping or stopped." ) );
        }
        Tasks.emplace( [Task = static_cast<TFunction<void()> &&>( InTask ), Latch] () noexcept
        {
            Task();
            HAL::TLockGuard LatchLock( Latch->Mutex );
            Latch->bFinished = true;
            Latch->Done.NotifyAll();
        } );
    }
    Wake.NotifyOne();

    HAL::TUniqueLock Lock( Latch->Mutex );
    Latch->Done.Wait( Lock, [&Latch] () noexcept -> Bool
    {
        return Latch->bFinished;
    } );
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLContext::Submit ( FOpenGLSubmission &&InSubmission ) noexcept
{
    {
        HAL::TLockGuard Lock( SchedulerMutex );
        Pending.push( static_cast<FOpenGLSubmission &&>( InSubmission ) );
    }
    PendingSubmissionCount.fetch_add( 1ULL, std::memory_order_release );
    Wake.NotifyOne();
    return {};
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::SetDebugSink ( RHI::IRHIDebugSink *InSink ) noexcept
{
    const HAL::TLockGuard Lock( DebugSinkMutex );
    DebugSink = InSink;
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::MarkDeviceLost () noexcept
{
    bDeviceLost.store( true );
    /**
     * INFO: Loss wakes waiters immediately: the reset path must not wait for a stuck replay.
     */
    PublishUnavailable();

    if ( IsExecutorThread() )
    {
        FailAllSubmissions( MakeLossAbandonError() );
    }
    else
    {
        ( void )ExecuteOnGLThread( [this] () noexcept
        {
            FailAllSubmissions( MakeLossAbandonError() );
        } );
    }
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::MarkDeviceClosed () noexcept
{
    const auto FailAndWake = [this] () noexcept
    {
        FailAllSubmissions( MakeCloseAbandonError() );
        /**
         * INFO: queue completions are published by OnFailure before waiters wake.
         */
        PublishUnavailable();
    };

    if ( IsExecutorThread() )
    {
        FailAndWake();
        return;
    }
    if ( not ExecuteOnGLThread( FailAndWake ) )
    {
        /**
         * INFO: The executor is already stopping/stopped; Worker() has retired the work.
         */
        PublishUnavailable();
    }
}

/* */

Lumen::Bool Lumen::RHIOpenGL::FOpenGLContext::IsDeviceLost () const noexcept
{
    return bDeviceLost.load();
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::EmitDebugMessage ( RHI::FRHIDebugMessage InMessage ) noexcept
{
    RHI::IRHIDebugSink *Sink = nullptr;
    {
        const HAL::TLockGuard Lock( DebugSinkMutex );
        Sink = DebugSink;
    }
    if ( Sink != nullptr )
    {
        Sink->Emit( InMessage );
    }
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLContext::DeferRelease ( const RHI::FRHITimelineValue InRequired,
                                                                          TFunction<void()> InRelease ) noexcept
{
    if ( RHI::IsRHICompletionReached( RHI::FRHITimelineValue{ CompletedTimeline.load() }, InRequired ) )
    {
        return ExecuteOnGLThread( static_cast<TFunction<void()> &&>( InRelease ) );
    }
    return DeferredReleases.Enqueue( InRequired, static_cast<TFunction<void()> &&>( InRelease ) );
}

/**
 * Private
 */

/* */

Lumen::RHIOpenGL::FOpenGLContext::FOpenGLContext ( const Bool bDebugEnabled,
                                                   const FOpenGLNativeWindowDesc *InNativeWindow ) noexcept
    : bEnableDebug( bDebugEnabled ),
      NativeWindow( InNativeWindow != nullptr ? TOptional<FOpenGLNativeWindowDesc>( *InNativeWindow )
                                              : TOptional<FOpenGLNativeWindowDesc>{} )
{
    /* */
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLContext::Start () noexcept
{
    WorkerThread = FThread( [this] ( FStopToken InStopToken ) noexcept
    {
        Worker( std::move( InStopToken ) );
    } );
    if ( not WorkerThread.IsJoinable() )
    {
        return MakeUnexpected(
            RHI::MakeRHIBackendFailure( RHI::ERHIErrorCondition::Device, "Unable to start the OpenGL Executor thread." ) );
    }

    TOptional<RHI::FRHIError> StartupError;
    {
        HAL::TUniqueLock Lock( QueueMutex );
        Wake.Wait( Lock, [this] () noexcept -> Bool
        {
            return bReady;
        } );
        if ( InitError )
        {
            StartupError = InitError;
            /**
             * INFO: The worker has published readiness and will not enter its task loop. Claim
             *       the stop here: Shutdown() must not post a drain nobody would execute.
             */
            bStopping.store( true );
        }
    }
    if ( StartupError )
    {
        ( void )WorkerThread.RequestStop();
        Wake.NotifyAll();
        if ( WorkerThread.IsJoinable() and not IsExecutorThread() )
        {
            WorkerThread.Join();
        }
        return MakeUnexpected( *StartupError );
    }
    return {};
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::NotifyDebugMessage ( const GLenum InSource,
                                                            const GLenum InType,
                                                            const GLenum InSeverity,
                                                            const UInt32 InCode,
                                                            const GLsizei InLength,
                                                            const AnsiChar *InText ) const noexcept
{
    FStringView Text = InLength > 0 ? FStringView( InText, static_cast<USize>( InLength ) ) : FStringView( InText );
    const RHI::FRHIDebugMessage Message(
        MapDebugSeverity( InSeverity ),
        InType == GlDebugTypeErrorCode ? RHI::ERHIDebugCategory::Validation : RHI::ERHIDebugCategory::General, InCode, Text );
    ( void )InSource;

    RHI::IRHIDebugSink *Sink = nullptr;
    {
        HAL::TLockGuard Lock( DebugSinkMutex );
        const Float64 Now   = HAL::FPlatformTime::Seconds();
        const auto Previous = RecentMessages.find( InCode );
        if ( Previous != RecentMessages.end() and Now - Previous->second < 0.25 )
        {
            return;
        }
        RecentMessages[InCode] = Now;
        if ( RecentMessages.size() > 64U )
        {
            RecentMessages.clear();
        }
        Sink = DebugSink;
    }
    if ( Sink != nullptr )
    {
        Sink->Emit( Message );
    }
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::TrackQueryPoll ( TFunction<Bool()> InPoll ) noexcept
{
    if ( not InPoll )
    {
        return;
    }
    const HAL::TLockGuard Lock( SchedulerMutex );
    PendingQueryPolls.push_back( static_cast<TFunction<Bool()> &&>( InPoll ) );
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::PollPendingQueries () noexcept
{
    TVector<TFunction<Bool()>> Polls;
    {
        const HAL::TLockGuard Lock( SchedulerMutex );
        Polls = static_cast<TVector<TFunction<Bool()>> &&>( PendingQueryPolls );
        PendingQueryPolls.clear();
    }
    for ( TFunction<Bool()> &Poll : Polls )
    {
        if ( Poll and not Poll() )
        {
            HAL::TLockGuard Lock( SchedulerMutex );
            PendingQueryPolls.push_back( static_cast<TFunction<Bool()> &&>( Poll ) );
        }
    }
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::PollResetStatus () noexcept
{
    if ( Dispatch.GetGraphicsResetStatus == nullptr or bResetReported.load() )
    {
        return;
    }
    const GLenum Status = Dispatch.GetGraphicsResetStatus();
    if ( Status == GlNoError )
    {
        return;
    }
    bResetReported.store( true );

    EmitDebugMessage( RHI::FRHIDebugMessage( RHI::ERHIDebugSeverity::Error, RHI::ERHIDebugCategory::General,
                                             static_cast<UInt32>( Status ), "The OpenGL graphics context was reset." ) );
    MarkDeviceLost();
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::RetireSubmission ( FOpenGLSubmission &&InSubmission,
                                                          const RHI::FRHIExpected &InResult ) noexcept
{
    LUMEN_ASSERT( IsExecutorThread() );

    /** M4.2: publish query results before the queue completion value becomes visible. */
    PollPendingQueries();

    /* Advance before the callback: a waiter released by OnComplete/OnFailure may destroy
     * retained objects, and DeferRelease then sees the value already reached. */
    const UInt64 Value = InSubmission.Completion.Value;
    if ( Value > CompletedTimeline.load() )
    {
        CompletedTimeline.store( Value );
    }
    ( void )DeferredReleases.Poll( RHI::FRHITimelineValue{ CompletedTimeline.load() } );

    if ( InResult )
    {
        Algo::ForEach( InSubmission.Signals,
                       [] ( const TPair<TSharedPtr<RHI::IRHISemaphore>, UInt64> &InSignal ) noexcept -> Bool
        {
            return static_cast<Bool>( InSignal.first );
        }, [] ( const TPair<TSharedPtr<RHI::IRHISemaphore>, UInt64> &InSignal ) noexcept
        {
            ( void )InSignal.first->Signal( InSignal.second );
        } );
        if ( InSubmission.OnComplete )
        {
            InSubmission.OnComplete();
        }
    }
    else
    {
        EmitDebugMessage( RHI::FRHIDebugMessage( RHI::ERHIDebugSeverity::Error, RHI::ERHIDebugCategory::General, 0U,
                                                 InResult.Error().Message ) );
        if ( InSubmission.OnFailure )
        {
            InSubmission.OnFailure( InResult.Error() );
        }
    }
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::StepScheduler () noexcept
{
    {
        HAL::TLockGuard Lock( SchedulerMutex );
        UInt64 DrainedCount = 0ULL;
        while ( not Pending.empty() )
        {
            Blocked.push_back( static_cast<FOpenGLSubmission &&>( Pending.front() ) );
            Pending.pop();
            ++DrainedCount;
        }
        PendingSubmissionCount.fetch_sub( DrainedCount, std::memory_order_release );
    }

    PollPendingQueries();

    /**
     * INFO: Stable in-place partition: ready submissions replay in arrival order, the rest compact to
     *       the front. Erasing at the read index made draining a burst quadratic in Blocked size.
     */
    const USize BlockedCountAtEntry = Blocked.size();
    USize BlockedWriteIndex         = 0U;

    /**
     * INFO: Every submission replayed by this pass shares one fence, created after the last replay:
     *       fences signal in stream order, so the batch completes exactly when its tail does. Entries
     *       are pushed to ActiveFences as they replay (sync still nullptr, assigned below) so a
     *       FailAllSubmissions from a terminal callback still sees and fails them.
     */
    const USize BatchStartIndex = ActiveFences.size();
    for ( USize BlockedReadIndex = 0U; BlockedReadIndex < Blocked.size(); ++BlockedReadIndex )
    {
        const Bool bDependenciesReady =
            not Algo::AnyOf( Blocked[BlockedReadIndex].Waits, [] ( const auto &InWait ) noexcept -> Bool
        {
            return not InWait.first or InWait.first->GetValue() < InWait.second;
        } );
        if ( not bDependenciesReady )
        {
            if ( BlockedWriteIndex < BlockedReadIndex )
            {
                Blocked[BlockedWriteIndex] = static_cast<FOpenGLSubmission &&>( Blocked[BlockedReadIndex] );
            }
            ++BlockedWriteIndex;
            continue;
        }

        FOpenGLSubmission Ready          = static_cast<FOpenGLSubmission &&>( Blocked[BlockedReadIndex] );
        const RHI::FRHIExpected Replayed = Ready.Replay ? Ready.Replay() : RHI::FRHIExpected{};
        if ( not Replayed )
        {
            /*
             * INFO: a failed replay is terminal. No fence, no signals, no OnComplete.
             */
            RetireSubmission( static_cast<FOpenGLSubmission &&>( Ready ), Replayed );
            continue;
        }

        FActiveFence Fence;
        Fence.Submission = static_cast<FOpenGLSubmission &&>( Ready );
        ActiveFences.push_back( static_cast<FActiveFence &&>( Fence ) );
    }
    /**
     * INFO: A RetireSubmission callback may have failed every submission (device closure), which
     *       clears Blocked underneath this loop; only compact when the vector is untouched.
     */
    if ( Blocked.size() == BlockedCountAtEntry )
    {
        Blocked.resize( BlockedWriteIndex );
    }

    if ( ActiveFences.size() > BatchStartIndex )
    {
        GLsync Sync = Dispatch.FenceSync != nullptr ? Dispatch.FenceSync( GlSyncGpuCommandsComplete, 0U ) : nullptr;
        if ( Dispatch.Flush != nullptr )
        {
            Dispatch.Flush();
        }
        if ( Sync == nullptr )
        {
            /*
             * INFO: FenceSync is a required entry point; this is an unreachable fallback: retire the
             *       batch segment in order, unless a terminal callback cleared the vector beneath us.
             */
            const USize ActiveFenceCountAfterBatch = ActiveFences.size();
            for ( USize BatchIndex = BatchStartIndex; BatchIndex < ActiveFenceCountAfterBatch; ++BatchIndex )
            {
                if ( BatchIndex >= ActiveFences.size() )
                {
                    break;
                }
                FOpenGLSubmission Completed = static_cast<FOpenGLSubmission &&>( ActiveFences[BatchIndex].Submission );
                RetireSubmission( static_cast<FOpenGLSubmission &&>( Completed ), RHI::FRHIExpected{} );
            }
            if ( ActiveFences.size() == ActiveFenceCountAfterBatch )
            {
                ActiveFences.resize( BatchStartIndex );
            }
        }
        else
        {
            /**
             * INFO: Only the first entry of the batch owns the shared sync; the poll scan inherits
             *       its status for the nullptr followers, and FailAllSubmissions collects the sync
             *       exactly once, from that owner.
             */
            ActiveFences[BatchStartIndex].Sync = Sync;
        }
    }

    PollPendingQueries();

    /**
     * INFO: Fences signal in stream order, so the first timeout ends the scan: no later fence can
     *       have signalled. Retired entries form a prefix, erased once below instead of per fence.
     */
    const USize ActiveFenceCountAtEntry = ActiveFences.size();
    USize RetiredFenceCount             = 0U;
    EFenceWaitStatus LastWaitStatus     = EFenceWaitStatus::Failed;
    Bool bHasLastWaitStatus             = false;
    for ( USize FenceIndex = 0U; FenceIndex < ActiveFences.size(); ++FenceIndex )
    {
        /**
         * INFO: Batch followers carry a nullptr sync and inherit their owner's status: the owner is
         *       polled first in this same scan, and a timeout breaks before any follower is reached.
         */
        EFenceWaitStatus WaitStatus = EFenceWaitStatus::Failed;
        if ( ActiveFences[FenceIndex].Sync != nullptr )
        {
            const GLenum Status = Dispatch.ClientWaitSync( ActiveFences[FenceIndex].Sync, GlSyncFlushCommandsBit, 0ULL );
            WaitStatus          = ClassifyFenceWaitStatus( Status );
            LastWaitStatus      = WaitStatus;
            bHasLastWaitStatus  = true;
        }
        else if ( bHasLastWaitStatus )
        {
            WaitStatus = LastWaitStatus;
        }
        if ( WaitStatus == EFenceWaitStatus::Timeout )
        {
            break;
        }
        if ( ActiveFences[FenceIndex].Sync != nullptr and Dispatch.DeleteSync != nullptr )
        {
            Dispatch.DeleteSync( ActiveFences[FenceIndex].Sync );
        }
        FOpenGLSubmission Completed = static_cast<FOpenGLSubmission &&>( ActiveFences[FenceIndex].Submission );
        /**
         * INFO: Consumed before RetireSubmission: its entry is erased lazily below, and a closure
         *       callback failing every submission must not delete this sync a second time.
         */
        ActiveFences[FenceIndex].Sync = nullptr;
        ++RetiredFenceCount;

        if ( WaitStatus == EFenceWaitStatus::Failed )
        {
            /**
             * INFO: glClientWaitSync failed (or returned an unknown result): drain the sticky
             *       native error so it cannot poison the next replay's GetError() check.
             */
            const GLenum NativeError = Dispatch.GetError != nullptr ? Dispatch.GetError() : GlNoError;
            EmitDebugMessage( RHI::FRHIDebugMessage( RHI::ERHIDebugSeverity::Error, RHI::ERHIDebugCategory::General,
                                                     static_cast<UInt32>( NativeError ),
                                                     "glClientWaitSync did not report fence completion." ) );
            RetireSubmission(
                static_cast<FOpenGLSubmission &&>( Completed ),
                MakeUnexpected( RHI::MakeRHIBackendFailure( RHI::ERHIErrorCondition::Queue, "OpenGL fence wait failed." ) ) );
        }
        else
        {
            RetireSubmission( static_cast<FOpenGLSubmission &&>( Completed ), RHI::FRHIExpected{} );
        }

        if ( ActiveFences.size() != ActiveFenceCountAtEntry )
        {
            /**
             * INFO: A terminal callback failed every remaining fence (device closure): the vector
             *       was cleared underneath us, so there is no prefix left to erase.
             */
            RetiredFenceCount = 0U;
            break;
        }
    }
    if ( RetiredFenceCount > 0U )
    {
        ActiveFences.erase( ActiveFences.begin(), ActiveFences.begin() + static_cast<ISize>( RetiredFenceCount ) );
    }
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::PublishUnavailable () noexcept
{
    {
        const HAL::TLockGuard Lock( WaitState.Mutex );
        WaitState.bUnavailable = true;
    }
    WaitState.Condition.NotifyAll();
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::FailAllSubmissions ( const RHI::FRHIError &InError ) noexcept
{
    LUMEN_ASSERT( IsExecutorThread() );

    TVector<FOpenGLSubmission> Abandoned;
    TVector<GLsync> ObsoleteSyncs;
    {
        HAL::TLockGuard Lock( SchedulerMutex );
        UInt64 DrainedCount = 0ULL;
        while ( not Pending.empty() )
        {
            Abandoned.push_back( static_cast<FOpenGLSubmission &&>( Pending.front() ) );
            Pending.pop();
            ++DrainedCount;
        }
        PendingSubmissionCount.fetch_sub( DrainedCount, std::memory_order_release );
        Algo::ForEach( Blocked, [&Abandoned] ( FOpenGLSubmission &InSubmission ) noexcept
        {
            Abandoned.push_back( static_cast<FOpenGLSubmission &&>( InSubmission ) );
        } );
        Blocked.clear();
        Algo::ForEach( ActiveFences, [&Abandoned, &ObsoleteSyncs] ( FActiveFence &InFence ) noexcept
        {
            if ( InFence.Sync != nullptr )
            {
                ObsoleteSyncs.push_back( InFence.Sync );
                InFence.Sync = nullptr;
            }
            Abandoned.push_back( static_cast<FOpenGLSubmission &&>( InFence.Submission ) );
        } );
        ActiveFences.clear();
    }

    /**
     * INFO: Native GL calls run outside SchedulerMutex
     */
    if ( Dispatch.DeleteSync != nullptr )
    {
        Algo::ForEach( ObsoleteSyncs, [this] ( GLsync InSync ) noexcept
        {
            Dispatch.DeleteSync( InSync );
        } );
    }

    Algo::ForEach( Abandoned,
                   [] ( FOpenGLSubmission &InSubmission ) noexcept -> Bool
    {
        return static_cast<Bool>( InSubmission.OnFailure );
    }, [&InError] ( FOpenGLSubmission &InSubmission ) noexcept
    {
        InSubmission.OnFailure( InError );
    } );
}

/* */

void Lumen::RHIOpenGL::FOpenGLContext::Worker ( const FStopToken InStopToken ) noexcept
{
    ExecutorThreadId.store( FThread::GetCurrentId() );
    if ( GForceInitFailure.load() )
    {
        InitError = TOptional<RHI::FRHIError>(
            RHI::MakeRHIBackendFailure( RHI::ERHIErrorCondition::Device, "OpenGL initialization failed in tests." ) );
    }
    else
    {
        const TExpected<void, RHI::FRHIError> Initialized =
            NativeContext.Initialize( bEnableDebug, NativeWindow ? &*NativeWindow : nullptr );
        if ( not Initialized )
        {
            InitError = TOptional<RHI::FRHIError>( Initialized.Error() );
        }
    }
    if ( not InitError )
    {
        const TExpected<void, RHI::FRHIError> Loaded = LoadGLDispatchTable( Dispatch, NativeContext );
        if ( not Loaded )
        {
            InitError = TOptional<RHI::FRHIError>( Loaded.Error() );
        }
        else
        {
            Dispatch.ClipControl( GlLowerLeft, GlZeroToOne );
            if ( Dispatch.DebugMessageCallback != nullptr )
            {
                Dispatch.DebugMessageCallback( &DebugMessageThunk, this );
            }
        }
    }

    {
        HAL::TLockGuard Lock( QueueMutex );
        bReady = true;
    }
    Wake.NotifyAll();
    if ( InitError )
    {
        NativeContext.Shutdown();
        return;
    }

    UInt64 AwaitedValue         = 0ULL;
    Float64 AwaitStartSeconds   = 0.0;
    Float64 TypicalFenceSeconds = 0.0;
    for ( ;; )
    {
        TFunction<void()> Task;
        /**
         * INFO: Submissions and tasks both wake the worker. Pending submissions must be part of the
         *       wait predicate: Submit() notifies Wake, but the predicate used to ignore Pending, so a
         *       submission arriving while the worker slept in the timed wait was only picked up at the
         *       10 ms timeout (quantized up to a full Windows timer tick), taxing every frame with up
         *       to ~15 ms of pure wake latency. While fences are active this wait only checks for work, and
         *       the worker pauses below instead. Idle (no fences) keeps the timed wait.
         */
        const Float64 WaitSeconds = ActiveFences.empty() ? 0.01 : 0.0;
        {
            HAL::TUniqueLock Lock( QueueMutex );
            ( void )Wake.WaitFor( Lock, WaitSeconds, [this, &InStopToken] () noexcept -> Bool
            {
                /**
                 * INFO: Lock-free Pending mirror: taking SchedulerMutex here would invert the lock DAG
                 *       (the task queue ranks above it), so the predicate reads the atomic counter.
                 */
                return not Tasks.empty() or InStopToken.StopRequested() or
                       PendingSubmissionCount.load( std::memory_order_acquire ) > 0ULL;
            } );
            if ( not Tasks.empty() )
            {
                Task = static_cast<TFunction<void()> &&>( Tasks.front() );
                Tasks.pop();
            }
        }
        if ( Task )
        {
            /**
             * INFO: Submissions accepted before the task was posted are replayed before it runs: a presentation posted
             *       behind the frame that draws its image must reach GL behind it.
             */
            if ( PendingSubmissionCount.load( std::memory_order_acquire ) > 0ULL )
            {
                StepScheduler();
            }
            Task();
        }

        StepScheduler();
        PollResetStatus();

        /**
         * INFO: Spinning on the fences takes from the GPU the power they share on an integrated chip, but a sleep wakes
         *       late and leaves the GPU without work. So sleep while another submission is queued behind the oldest one,
         *       or for most of the time the last one took, and poll closely only after that. A wait in the driver
         *       (glClientWaitSync with a timeout) is no way out: the AMD Windows driver spins in it, and keeps a thread
         *       of its own spinning beside.
         */
        const UInt64 OldestValue = ActiveFences.empty() ? 0ULL : ActiveFences.front().Submission.Completion.Value;
        if ( OldestValue != AwaitedValue )
        {
            const Float64 NowSeconds = HAL::FPlatformTime::Seconds();
            if ( AwaitedValue != 0ULL )
            {
                TypicalFenceSeconds = NowSeconds - AwaitStartSeconds;
            }
            AwaitStartSeconds = NowSeconds;
            AwaitedValue      = OldestValue;
        }
        else if ( OldestValue != 0ULL and not Task )
        {
            const Float64 ElapsedSeconds = HAL::FPlatformTime::Seconds() - AwaitStartSeconds;
            if ( ActiveFences.size() > 1ULL or ElapsedSeconds < TypicalFenceSeconds * FenceSleepShare - FencePollSeconds )
            {
                HAL::FPlatformTime::Sleep( FencePollSeconds );
            }
            else
            {
                FThread::Yield();
            }
        }

        /**
         * INFO: A submission blocked on a semaphore that is never signalled would keep the
         *       worker alive forever. Fail and release all not-yet-replayed work on stop.
         */
        if ( InStopToken.StopRequested() )
        {
            FailAllSubmissions( MakeStopAbandonError() );
        }

        Bool bPending = false;
        {
            const HAL::TLockGuard Lock( SchedulerMutex );
            bPending = not Pending.empty();
        }
        Bool bTasksQueued = false;
        {
            const HAL::TLockGuard Lock( QueueMutex );
            bTasksQueued = not Tasks.empty();
        }
        if ( InStopToken.StopRequested() and not Task and not bTasksQueued and not bPending and Blocked.empty() and
             ActiveFences.empty() )
        {
            break;
        }
    }

    if ( Dispatch.DebugMessageCallback != nullptr )
    {
        Dispatch.DebugMessageCallback( nullptr, nullptr );
    }
    ( void )DeferredReleases.Drain();
    NativeContext.Shutdown();
}
