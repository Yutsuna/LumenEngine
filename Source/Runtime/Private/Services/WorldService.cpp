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

Lumen::FWorld *Lumen::FWorldHandle::Get () const noexcept
{
    return IsValid() ? &Lease->World : nullptr;
}

/* */

Lumen::UInt64 Lumen::FWorldHandle::GetLastCompletedFrame () const noexcept
{
    return Lease.IsValid() ? Lease->LastCompletedFrame.load( std::memory_order_relaxed ) : 0ULL;
}

/* */

Lumen::FWorldIngressJournal *Lumen::FWorldHandle::GetJournal () const noexcept
{
    return IsValid() ? &Lease->Journal : nullptr;
}

/* */

Lumen::TExpected<void, Lumen::EWorldPostError> Lumen::FWorldHandle::Post ( const ActorID InTarget,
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
    const auto Posted       = Lease->Journal.AppendMessage( FrameIndex, InTarget, InvalidActorID, InMessage );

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

Lumen::FWorld *Lumen::FWorldOwner::Get () const noexcept
{
    return IsValid() ? &Lease->World : nullptr;
}

/* */

Lumen::UInt64 Lumen::FWorldOwner::GetLastCompletedFrame () const noexcept
{
    return Lease.IsValid() ? Lease->LastCompletedFrame.load( std::memory_order_relaxed ) : 0ULL;
}

/* */

Lumen::FWorldIngressJournal *Lumen::FWorldOwner::GetJournal () const noexcept
{
    return IsValid() ? &Lease->Journal : nullptr;
}

/* */

Lumen::TExpected<void, Lumen::EWorldPostError> Lumen::FWorldOwner::Post ( const ActorID InTarget,
                                                                          const FMessage &InMessage ) const noexcept
{
    return FWorldHandle( Lease ).Post( InTarget, InMessage );
}

/* */

Lumen::FWorldOwner::operator Lumen::FWorldHandle () const noexcept
{
    return FWorldHandle( Lease );
}
