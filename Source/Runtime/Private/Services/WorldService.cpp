/**
 * @file WorldService.cpp
 * @brief Lifecycle and shared-lease implementation of the World service handles.
 */

#include <Services/WorldService.hpp>

#include <Engine/Modules/EngineWorldLease.hpp>

/**
 * Public
 */

Lumen::FWorldHandle::FWorldHandle ( TSharedPtr<Runtime::Internal::FWorldLease> InLease ) noexcept : Lease( std::move( InLease ) )
{
    /* */
}

/* */

void Lumen::FWorldHandle::Reset () noexcept
{
    Lease.Reset();
}

/* */

Lumen::Bool Lumen::FWorldHandle::IsValid () const noexcept
{
    return Lease.IsValid() and not Lease->IsCloseRequested();
}

/* */

Lumen::UInt64 Lumen::FWorldHandle::GetLastCompletedFrame () const noexcept
{
    return Lease.IsValid() ? Lease->LastCompletedFrame.load( std::memory_order_relaxed ) : 0ULL;
}

/* */

Lumen::UInt64 Lumen::FWorldHandle::GetWorldId () const noexcept
{
    const TSharedPtr<Runtime::Internal::FWorldLease> RetainedLease = Lease;
    return RetainedLease.IsValid() and not RetainedLease->IsCloseRequested() ? RetainedLease->World.GetWorldId() : 0ULL;
}

/* */

Lumen::TExpected<void, Lumen::EWorldPostError> Lumen::FWorldHandle::Post ( const FActorId InTarget,
                                                                           const FMessage &InMessage ) const noexcept
{
    if ( not Lease.IsValid() )
    {
        return MakeUnexpected( EWorldPostError::InvalidHandle );
    }
    if ( Lease->IsCloseRequested() ) [[unlikely]]
    {
        return MakeUnexpected( EWorldPostError::WorldClosed );
    }

    const UInt64 FrameIndex = Lease->World.GetFrameIndex() + 1ULL;
    const auto Posted       = Lease->Journal.AppendMessage( FrameIndex, InTarget, InvalidActorId, InMessage );

    if ( Posted )
    {
        return {};
    }

    return MakeUnexpected( Posted.Error() == EWorldIngressError::CapacityExceeded ? EWorldPostError::CapacityExceeded
                                                                                  : EWorldPostError::FrameOrderViolation );
}

/* */

const Lumen::TSharedPtr<Lumen::Runtime::Internal::FWorldLease> &Lumen::FWorldHandle::GetLease () const noexcept
{
    return Lease;
}

/* */

Lumen::FWorldOwner::FWorldOwner ( TSharedPtr<Runtime::Internal::FWorldLease> InLease ) noexcept : Lease( std::move( InLease ) )
{
    /* */
}

/* */

Lumen::FWorldOwner::FWorldOwner ( FWorldOwner &&InOther ) noexcept : Lease( std::move( InOther.Lease ) )
{
    /* */
}

/* */

Lumen::FWorldOwner &Lumen::FWorldOwner::operator=( FWorldOwner &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        Lease = std::move( InOther.Lease );
    }
    return *this;
}

/* */

Lumen::FWorldOwner::~FWorldOwner () noexcept
{
    Reset();
}

/* */

void Lumen::FWorldOwner::Reset () noexcept
{
    if ( Lease.IsValid() )
    {
        Lease->RequestClose();
    }
    Lease.Reset();
}

/* */

Lumen::Bool Lumen::FWorldOwner::IsValid () const noexcept
{
    return Lease.IsValid() and not Lease->IsCloseRequested();
}

/* */

Lumen::UInt64 Lumen::FWorldOwner::GetLastCompletedFrame () const noexcept
{
    return Lease.IsValid() ? Lease->LastCompletedFrame.load( std::memory_order_relaxed ) : 0ULL;
}

/* */

Lumen::UInt64 Lumen::FWorldOwner::GetWorldId () const noexcept
{
    return FWorldHandle( Lease ).GetWorldId();
}

/* */

Lumen::TExpected<void, Lumen::EWorldPostError> Lumen::FWorldOwner::Post ( const FActorId InTarget,
                                                                          const FMessage &InMessage ) const noexcept
{
    return FWorldHandle( Lease ).Post( InTarget, InMessage );
}

/* */

Lumen::FWorldOwner::operator Lumen::FWorldHandle () const noexcept
{
    return FWorldHandle( Lease );
}

/* */

Lumen::FWorldOwner::operator Lumen::FWorldControl () const noexcept
{
    return FWorldControl( Lease );
}

/* */

Lumen::TExpected<void, Lumen::EActorDestroyError> Lumen::FWorldOwner::DestroyActor ( const FActorId InActorId ) noexcept
{
    return FWorldControl( Lease ).DestroyActor( InActorId );
}

/* */

Lumen::TExpected<void, Lumen::EWorldRenderContentError> Lumen::FWorldOwner::AttachMesh ( const FActorId InActorId,
                                                                                         const FMeshAttachment &InMesh ) noexcept
{
    return FWorldControl( Lease ).AttachMesh( InActorId, InMesh );
}

/* */

Lumen::TExpected<void, Lumen::EWorldRenderContentError> Lumen::FWorldOwner::DetachMesh ( const FActorId InActorId ) noexcept
{
    return FWorldControl( Lease ).DetachMesh( InActorId );
}

/* */

Lumen::FWorldControl::FWorldControl ( TSharedPtr<Runtime::Internal::FWorldLease> InLease, FString InGuest ) noexcept
    : Lease( std::move( InLease ) ), Guest( std::move( InGuest ) )
{
    /* */
}

/* */

Lumen::Bool Lumen::FWorldControl::IsValid () const noexcept
{
    return Lease.IsValid() and not Lease->IsCloseRequested();
}

/* */

Lumen::UInt64 Lumen::FWorldControl::GetWorldId () const noexcept
{
    return FWorldHandle( Lease ).GetWorldId();
}

/* */

Lumen::FWorldControl::operator Lumen::FWorldHandle () const noexcept
{
    return FWorldHandle( Lease );
}

/* */

Lumen::TExpected<void, Lumen::EActorDestroyError> Lumen::FWorldControl::DestroyActor ( const FActorId InActorId ) const noexcept
{
    /**
     * INFO: Destroying runs the actor's teardown hooks, which may drop the last lease but this one.
     */
    const TSharedPtr<Runtime::Internal::FWorldLease> RetainedLease = Lease;
    FWorld *const World                                            = GetOpenWorld();
    if ( World == nullptr ) [[unlikely]]
    {
        return MakeUnexpected( EActorDestroyError::WorldClosed );
    }
    return World->DestroyActor( InActorId );
}

/* */

Lumen::TExpected<void, Lumen::EWorldRenderContentError>
Lumen::FWorldControl::AttachMesh ( const FActorId InActorId, const FMeshAttachment &InMesh ) const noexcept
{
    /**
     * INFO: Lease liveness is a Runtime fact and is checked first: a default-constructed or
     *       moved-from handle must never reach the world's POD record. The scene-level id guard
     *       remains as defense in depth. Closure is rechecked before the world call and again before
     *       retention (a reentrant owner reset during OnSpawn must not resurrect a lease into the
     *       closed world); handles are retained only after the world accepts the attachment, so a
     *       refusal leaves no orphan lease behind.
     */
    const TSharedPtr<Runtime::Internal::FWorldLease> RetainedLease = Lease;
    FWorld *const World                                            = GetOpenWorld();
    if ( World == nullptr ) [[unlikely]]
    {
        return MakeUnexpected( EWorldRenderContentError::WorldClosed );
    }
    if ( not InMesh.Geometry.IsValid() ) [[unlikely]]
    {
        return MakeUnexpected( EWorldRenderContentError::InvalidGeometry );
    }

    LUMEN_TRY( World->AttachMesh( InActorId, InMesh.Geometry.GetId(), InMesh.Material.GetId() ) );

    /**
     * INFO: The last closure recheck runs inside the lock, atomically with the retention insert: a
     *       racing RequestClose either lands first (seen here, record undone below) or clears after
     *       the insert and takes the entry with it.
     */
    Bool bClosed = false;
    {
        const HAL::TUniqueLock<HAL::FPlatformMutex> Lock( RetainedLease->Mutex );
        if ( RetainedLease->IsCloseRequested() ) [[unlikely]]
        {
            bClosed = true;
        }
        else
        {
            RetainedLease->MeshAttachments.insert_or_assign( InActorId, InMesh );
        }
    }
    if ( bClosed ) [[unlikely]]
    {
        static_cast<void>( World->DetachMesh( InActorId ) );
        return MakeUnexpected( EWorldRenderContentError::WorldClosed );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::EWorldRenderContentError>
Lumen::FWorldControl::DetachMesh ( const FActorId InActorId ) const noexcept
{
    const TSharedPtr<Runtime::Internal::FWorldLease> RetainedLease = Lease;
    FWorld *const World                                            = GetOpenWorld();
    if ( World == nullptr ) [[unlikely]]
    {
        return MakeUnexpected( EWorldRenderContentError::WorldClosed );
    }

    const TExpected<void, EWorldRenderContentError> Detached = World->DetachMesh( InActorId );
    if ( Detached or Detached.Error() == EWorldRenderContentError::UnknownActor )
    {
        /**
         * INFO: When the actor is already gone its world record is gone too; release the lease either way.
         */
        const HAL::TUniqueLock<HAL::FPlatformMutex> Lock( RetainedLease->Mutex );
        RetainedLease->MeshAttachments.erase( InActorId );
    }
    return Detached;
}

/**
 * Private
 */

Lumen::FWorld *Lumen::FWorldControl::GetOpenWorld () const noexcept
{
    return IsValid() ? &Lease->World : nullptr;
}

/* */

void Lumen::FWorldControl::RecordSpawn ( const FActorId InActorId ) const noexcept
{
    if ( not Guest.empty() )
    {
        Lease->GuestActors[Guest].push_back( InActorId );
    }
}

/* */

void Lumen::FWorldControl::RecordPendingDestroy ( const FActorId InActorId ) const noexcept
{
    Lease->RecordPendingDestroy( InActorId );
}
