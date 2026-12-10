/**
 * @file OrbitService.cpp
 * @brief FOrbitHandle lease mechanics and the orbit lease-state counters.
 */

#include <Services/OrbitService.hpp>

#include <Engine/Modules/EngineOrbitLeaseState.hpp>

/**
 * Private
 */

void Lumen::Runtime::Internal::FOrbitLeaseState::RetainPublicLease () noexcept
{
    PublicLeases.fetch_add( 1U, std::memory_order_relaxed );
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FOrbitLeaseState::ReleasePublicLease () noexcept
{
    const UInt32 Remaining = PublicLeases.fetch_sub( 1U, std::memory_order_acq_rel ) - 1U;
    if ( Remaining == 0U )
    {
        bReleased.store( true, std::memory_order_release );
        return true;
    }
    return false;
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FOrbitLeaseState::IsReleased () const noexcept
{
    return bReleased.load( std::memory_order_acquire );
}

/**
 * Public
 */

Lumen::FOrbitHandle::FOrbitHandle ( const FOrbitHandle &InOther ) noexcept : State( InOther.State )
{
    if ( State.IsValid() )
    {
        State->RetainPublicLease();
    }
}

/* */

Lumen::FOrbitHandle::FOrbitHandle ( FOrbitHandle &&InOther ) noexcept : State( std::move( InOther.State ) )
{
    /* */
}

/* */

Lumen::FOrbitHandle &Lumen::FOrbitHandle::operator=( const FOrbitHandle &InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = InOther.State;
        if ( State.IsValid() )
        {
            State->RetainPublicLease();
        }
    }
    return *this;
}

/* */

Lumen::FOrbitHandle &Lumen::FOrbitHandle::operator=( FOrbitHandle &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = std::move( InOther.State );
    }
    return *this;
}

/* */

Lumen::FOrbitHandle::~FOrbitHandle () noexcept
{
    Reset();
}

/* */

void Lumen::FOrbitHandle::Reset () noexcept
{
    if ( State.IsValid() )
    {
        static_cast<void>( State->ReleasePublicLease() );
    }
    State.Reset();
}

/* */

Lumen::Bool Lumen::FOrbitHandle::IsValid () const noexcept
{
    return State.IsValid();
}

/* */

Lumen::FOrbitId Lumen::FOrbitHandle::GetId () const noexcept
{
    return State.IsValid() ? State->Id : InvalidOrbitId;
}

/* */

/**
 * Private
 */

Lumen::FOrbitHandle::FOrbitHandle ( TSharedPtr<Runtime::Internal::FOrbitLeaseState> InState ) noexcept
    : State( std::move( InState ) )
{
    LUMEN_ASSERT( State.IsValid() );
}
