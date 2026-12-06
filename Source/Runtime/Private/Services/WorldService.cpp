/**
 * @file WorldService.cpp
 * @brief RAII implementation of the World service handle.
 */

#include <Services/WorldService.hpp>

#include <Engine/Modules/EngineWorldLease.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>

/**
 * Public
 */

Lumen::FWorldHandle::FWorldHandle ( TSharedPtr<Runtime::Internal::FWorldLease> InLease ) noexcept : Lease( std::move( InLease ) )
{
    /* */
}

/* */

Lumen::FWorldHandle::FWorldHandle ( FWorldHandle &&InOther ) noexcept : Lease( std::move( InOther.Lease ) )
{
    /* */
}

/* */

Lumen::FWorldHandle &Lumen::FWorldHandle::operator=( FWorldHandle &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        Lease = std::move( InOther.Lease );
    }
    return *this;
}

/* */

Lumen::FWorldHandle::~FWorldHandle () noexcept
{
    Reset();
}

/* */

void Lumen::FWorldHandle::Reset () noexcept
{
    if ( Lease.IsValid() and Lease->Owner != nullptr )
    {
        Lease->Owner->ReleaseWorld( *Lease );
    }
    Lease.Reset();
}

/* */

Lumen::Bool Lumen::FWorldHandle::IsValid () const noexcept
{
    return Lease.IsValid() and Lease->Owner != nullptr;
}

/* */

Lumen::FWorld *Lumen::FWorldHandle::Get () const noexcept
{
    return IsValid() ? Lease->World.Get() : nullptr;
}

/* */

Lumen::UInt64 Lumen::FWorldHandle::GetLastCompletedFrame () const noexcept
{
    return Lease.IsValid() ? Lease->LastCompletedFrame : 0ULL;
}

/* */

Lumen::FWorldIngressJournal *Lumen::FWorldHandle::GetJournal () const noexcept
{
    return IsValid() ? &Lease->Journal : nullptr;
}

/* */

Lumen::TExpected<void, Lumen::EWorldPostError> Lumen::FWorldHandle::Post ( const ActorID InTarget,
                                                                           const FMessage &InMessage ) noexcept
{
    if ( not IsValid() )
    {
        return MakeUnexpected( EWorldPostError::InvalidHandle );
    }

    const UInt64 FrameIndex = Lease->World->GetFrameIndex() + 1ULL;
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
