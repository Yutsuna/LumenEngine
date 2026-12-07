/**
 * @file OpenGLQueryPool.cpp
 * @brief Implements GL query creation, scoped capture and result readback.
 */

#include <RHIOpenGL/Synchronization/OpenGLQueryPool.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>

#include <HAL/LockGuard.hpp>

#include <RHI/Queries/RHIQueryType.hpp>

#include <RHIOpenGL/Loader/GLDispatchTable.hpp>

#include <utility>

/**
 * File-local helpers
 */

namespace
{

[[nodiscard]] Lumen::RHIOpenGL::GLenum MapQueryTarget ( const Lumen::RHI::ERHIQueryType InType ) noexcept
{
    return InType == Lumen::RHI::ERHIQueryType::Timestamp ? Lumen::RHIOpenGL::GlTimestamp : Lumen::RHIOpenGL::GlSamplesPassed;
}

void DeleteQueryHandles ( const Lumen::RHIOpenGL::FGLDispatchTable &InDispatch,
                          const Lumen::TVector<Lumen::RHIOpenGL::GLuint> &InQueries ) noexcept
{
    Lumen::Algo::ForEach( InQueries,
                          [] ( const Lumen::RHIOpenGL::GLuint InHandle ) noexcept -> Lumen::Bool
    {
        return InHandle != 0U;
    }, [&InDispatch] ( const Lumen::RHIOpenGL::GLuint InHandle ) noexcept
    {
        InDispatch.DeleteQueries( 1, &InHandle );
    } );
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHIOpenGL::FOpenGLQueryPool>, Lumen::RHI::FRHIError>
Lumen::RHIOpenGL::FOpenGLQueryPool::Create ( TSharedRef<FOpenGLDeviceContext> InContext,
                                             const RHI::FRHIQueryPoolDesc &InDesc,
                                             const RHI::FRHIObjectId InId ) noexcept
{
    LUMEN_TRY_EXPECT_ERROR( InDesc.Validate() );
    if ( InDesc.Type == RHI::ERHIQueryType::PipelineStatistics )
    {
        return TUnexpected( RHI::MakeRHIUnsupported( RHI::ERHIErrorCondition::Query,
                                                     "Pipeline statistics queries are not supported by OpenGL." ) );
    }
    LUMEN_TRY_OPTIONAL_ERROR( InContext->GetUnavailableError( "QueryPool::Create" ) );

    TSharedRef<FOpenGLQueryPool> Pool =
        MakeShared<FOpenGLQueryPool>( static_cast<TSharedRef<FOpenGLDeviceContext> &&>( InContext ), InDesc, InId );
    TVector<GLuint> NativeQueries( static_cast<USize>( InDesc.Count ), 0U );
    GLenum NativeError               = GlNoError;
    const FGLDispatchTable &Dispatch = Pool->Context->GetDispatch();
    LUMEN_TRY_EXPECT_ERROR(
        Pool->Context->GetExecutor()->ExecuteOnGLThread( [&Dispatch, &NativeQueries, &NativeError, &InDesc] () noexcept
    {
        Dispatch.CreateQueries( MapQueryTarget( InDesc.Type ), static_cast<GLsizei>( InDesc.Count ), NativeQueries.data() );
        NativeError = Dispatch.GetError();
    } ) );
    if ( NativeError != GlNoError )
    {
        ( void )Pool->Context->GetExecutor()->ExecuteOnGLThread( [&Dispatch, NativeQueries] () noexcept
        {
            DeleteQueryHandles( Dispatch, NativeQueries );
        } );
        return TUnexpected( RHI::MakeRHIBackendFailure( RHI::ERHIErrorCondition::Query, "OpenGL refused query pool creation." ) );
    }
    if ( Algo::AnyOf( NativeQueries, [] ( const GLuint InHandle ) noexcept -> Bool
    {
        return InHandle == 0U;
    } ) )
    {
        ( void )Pool->Context->GetExecutor()->ExecuteOnGLThread( [&Dispatch, NativeQueries] () noexcept
        {
            DeleteQueryHandles( Dispatch, NativeQueries );
        } );
        return TUnexpected(
            RHI::MakeRHIBackendFailure( RHI::ERHIErrorCondition::Query, "OpenGL returned an invalid query handle." ) );
    }
    USize Index = 0ULL;
    for ( const GLuint NativeQuery : NativeQueries )
    {
        FOpenGLQueryPool::FQuerySlot Slot;
        Slot.Query           = NativeQuery;
        Pool->Handles[Index] = Pool->Slots.Acquire( std::move( Slot ) );
        ++Index;
    }
    return Pool;
}

Lumen::RHIOpenGL::FOpenGLQueryPool::FOpenGLQueryPool ( TSharedRef<FOpenGLDeviceContext> InContext,
                                                       const RHI::FRHIQueryPoolDesc &InDesc,
                                                       const RHI::FRHIObjectId InId ) noexcept
    : Identity( MakeOpenGLObjectBase<FOpenGLQueryPool>( InId ) ),
      Context( static_cast<TSharedRef<FOpenGLDeviceContext> &&>( InContext ) ), Desc( InDesc ),
      Slots( static_cast<USize>( InDesc.Count ) ), Handles( static_cast<USize>( InDesc.Count ) )
{
    /* */
}

Lumen::RHIOpenGL::FOpenGLQueryPool::~FOpenGLQueryPool () noexcept
{
    TVector<GLuint> NativeHandles;
    {
        HAL::TLockGuard<HAL::FPlatformRecursiveSharedMutex> Lock( Mutex );
        Slots.ForEachAlive( [&NativeHandles] ( const FSlotHandle &, FQuerySlot &InSlot ) noexcept
        {
            if ( InSlot.Query != 0U )
            {
                NativeHandles.push_back( InSlot.Query );
            }
        } );
    }
    if ( NativeHandles.empty() )
    {
        return;
    }
    const RHI::FRHITimelineValue Required{ Context->GetExecutor()->GetCompletedTimeline() };
    const TSharedRef<FOpenGLContext> Executor = Context->GetExecutor();
    const FGLDispatchTable *Dispatch          = &Context->GetDispatch();
    ( void )Context->GetExecutor()->DeferRelease( Required, [Executor, Dispatch, NativeHandles] () noexcept
    {
        ( void )Executor->ExecuteOnGLThread( [Dispatch, NativeHandles] () noexcept
        {
            DeleteQueryHandles( *Dispatch, NativeHandles );
        } );
    } );
}

LUMEN_RHI_OBJECT_FORWARDERS( RHIOpenGL, FOpenGLQueryPool );

const Lumen::RHI::FRHIQueryPoolDesc &Lumen::RHIOpenGL::FOpenGLQueryPool::GetDesc () const noexcept
{
    return Desc;
}

void Lumen::RHIOpenGL::FOpenGLQueryPool::Reset () noexcept
{
    HAL::TLockGuard<HAL::FPlatformRecursiveSharedMutex> Lock( Mutex );
    for ( FSlotHandle &Handle : Handles )
    {
        const TOptional<FQuerySlot *> Slot = Slots.Get( Handle );
        if ( not Slot )
        {
            continue;
        }
        const GLuint NativeQuery = ( *Slot )->Query;
        static_cast<void>( Slots.Release( Handle ) );
        FQuerySlot Fresh;
        Fresh.Query = NativeQuery;
        Handle      = Slots.Acquire( std::move( Fresh ) );
    }
}

Lumen::RHI::FRHIExpected
Lumen::RHIOpenGL::FOpenGLQueryPool::ReadResults ( const UInt32 InFirstQuery,
                                                  const UInt32 InQueryCount,
                                                  const TSpan<UInt64> InDestination,
                                                  const RHI::FRHITimelineValue InCompleted ) const noexcept
{
    const UInt32 ValueCount = RHI::GetRHIQueryValueCount( Desc.Type ).ValueOr( 0U );
    if ( InFirstQuery > Desc.Count or InQueryCount > Desc.Count - InFirstQuery or
         InDestination.size() < static_cast<USize>( InQueryCount ) * static_cast<USize>( ValueCount ) )
    {
        return TUnexpected( RHI::MakeRHIInvalidQuery( "Query readback range or destination is invalid." ) );
    }
    HAL::TLockGuard<HAL::FPlatformRecursiveSharedMutex> Lock( Mutex );
    for ( UInt32 QueryOffset = 0U; QueryOffset < InQueryCount; ++QueryOffset )
    {
        const USize Index                        = static_cast<USize>( InFirstQuery ) + static_cast<USize>( QueryOffset );
        const TOptional<const FQuerySlot *> Slot = Slots.Get( Handles[Index] );
        if ( not Slot or ( *Slot )->State != FQuerySlot::EState::Available or
             not RHI::IsRHICompletionReached( InCompleted, ( *Slot )->Availability ) )
        {
            return TUnexpected( RHI::FRHIError( RHI::ERHIErrorCode::InvalidState, RHI::ERHIErrorCondition::Query,
                                                "Requested query result is unavailable." ) );
        }
        for ( UInt32 ValueIndex = 0U; ValueIndex < ValueCount; ++ValueIndex )
        {
            const USize DestinationIndex =
                ( static_cast<USize>( QueryOffset ) * static_cast<USize>( ValueCount ) ) + static_cast<USize>( ValueIndex );
            InDestination[DestinationIndex] = ( *Slot )->Result;
        }
    }
    return {};
}

Lumen::RHIOpenGL::GLuint Lumen::RHIOpenGL::FOpenGLQueryPool::GetQuery ( const UInt32 InIndex ) const noexcept
{
    HAL::TLockGuard<HAL::FPlatformRecursiveSharedMutex> Lock( Mutex );
    if ( InIndex >= Handles.size() )
    {
        return 0U;
    }
    const TOptional<const FQuerySlot *> Slot = Slots.Get( Handles[InIndex] );
    return Slot ? ( *Slot )->Query : 0U;
}

Lumen::RHIOpenGL::GLenum Lumen::RHIOpenGL::FOpenGLQueryPool::GetNativeTarget () const noexcept
{
    return MapQueryTarget( Desc.Type );
}

Lumen::UInt32 Lumen::RHIOpenGL::FOpenGLQueryPool::GetGeneration ( const UInt32 InIndex ) const noexcept
{
    HAL::TLockGuard<HAL::FPlatformRecursiveSharedMutex> Lock( Mutex );
    return InIndex < Handles.size() ? Handles[InIndex].Generation : 0U;
}

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLQueryPool::Begin ( const UInt32 InIndex ) noexcept
{
    HAL::TLockGuard<HAL::FPlatformRecursiveSharedMutex> Lock( Mutex );
    if ( InIndex >= Handles.size() )
    {
        return TUnexpected( RHI::MakeRHIInvalidQuery( "Query index is out of range." ) );
    }
    const TOptional<FQuerySlot *> FoundSlot = Slots.Get( Handles[InIndex] );
    if ( not FoundSlot )
    {
        return TUnexpected( RHI::MakeRHIInvalidQuery( "Query index is out of range." ) );
    }
    FQuerySlot *const Slot = *FoundSlot;
    if ( Slot->State == FQuerySlot::EState::Active or Slot->State == FQuerySlot::EState::Pending )
    {
        return TUnexpected( RHI::FRHIError( RHI::ERHIErrorCode::InvalidState, RHI::ERHIErrorCondition::Query,
                                            "Query is already active or awaiting its result." ) );
    }
    Slot->State        = FQuerySlot::EState::Active;
    Slot->Result       = 0ULL;
    Slot->Availability = {};
    return {};
}

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLQueryPool::End ( const UInt32 InIndex ) noexcept
{
    HAL::TLockGuard<HAL::FPlatformRecursiveSharedMutex> Lock( Mutex );
    if ( InIndex >= Handles.size() )
    {
        return TUnexpected( RHI::MakeRHIInvalidQuery( "Query index is out of range." ) );
    }
    const TOptional<FQuerySlot *> FoundSlot = Slots.Get( Handles[InIndex] );
    if ( not FoundSlot )
    {
        return TUnexpected( RHI::MakeRHIInvalidQuery( "Query index is out of range." ) );
    }
    FQuerySlot *const Slot = *FoundSlot;
    if ( Slot->State != FQuerySlot::EState::Active )
    {
        return TUnexpected(
            RHI::FRHIError( RHI::ERHIErrorCode::InvalidState, RHI::ERHIErrorCondition::Query, "Query is not active." ) );
    }
    Slot->State        = FQuerySlot::EState::Pending;
    Slot->Result       = 0ULL;
    Slot->Availability = {};
    return {};
}

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::FOpenGLQueryPool::PublishResult ( const UInt32 InIndex,
                                                                             const UInt32 InGeneration,
                                                                             const UInt64 InValue,
                                                                             const RHI::FRHITimelineValue InCompletion ) noexcept
{
    HAL::TLockGuard<HAL::FPlatformRecursiveSharedMutex> Lock( Mutex );
    if ( InIndex >= Handles.size() )
    {
        return TUnexpected( RHI::MakeRHIInvalidQuery( "Query index is out of range." ) );
    }
    const TOptional<FQuerySlot *> Slot = Slots.Get( FSlotHandle{ .Index = InIndex, .Generation = InGeneration } );
    if ( not Slot or ( *Slot )->State != FQuerySlot::EState::Pending )
    {
        return TUnexpected( RHI::FRHIError( RHI::ERHIErrorCode::InvalidState, RHI::ERHIErrorCondition::Query,
                                            "Query result no longer matches the recorded query." ) );
    }
    ( *Slot )->State        = FQuerySlot::EState::Available;
    ( *Slot )->Result       = InValue;
    ( *Slot )->Availability = InCompletion;
    return {};
}

const Lumen::RHIOpenGL::FOpenGLDeviceContext &Lumen::RHIOpenGL::FOpenGLQueryPool::GetDeviceContext () const noexcept
{
    return *Context;
}
