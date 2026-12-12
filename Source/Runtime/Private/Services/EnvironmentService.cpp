/**
 * @file EnvironmentService.cpp
 * @brief FEnvironmentHandle lease mechanics and the environment lease-state counters.
 */

#include <Services/EnvironmentService.hpp>

#include <Engine/Modules/EngineEnvironmentLeaseState.hpp>

/**
 * Private
 */

void Lumen::Runtime::Internal::FEnvironmentLeaseState::RetainPublicLease () noexcept
{
    PublicLeases.fetch_add( 1U, std::memory_order_relaxed );
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FEnvironmentLeaseState::ReleasePublicLease () noexcept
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

Lumen::Bool Lumen::Runtime::Internal::FEnvironmentLeaseState::IsReleased () const noexcept
{
    return bReleased.load( std::memory_order_acquire );
}

/**
 * Public
 */

Lumen::FEnvironmentHandle::FEnvironmentHandle ( const FEnvironmentHandle &InOther ) noexcept : State( InOther.State )
{
    if ( State.IsValid() )
    {
        State->RetainPublicLease();
    }
}

/* */

Lumen::FEnvironmentHandle::FEnvironmentHandle ( FEnvironmentHandle &&InOther ) noexcept : State( std::move( InOther.State ) )
{
    /* */
}

/* */

Lumen::FEnvironmentHandle &Lumen::FEnvironmentHandle::operator=( const FEnvironmentHandle &InOther ) noexcept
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

Lumen::FEnvironmentHandle &Lumen::FEnvironmentHandle::operator=( FEnvironmentHandle &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = std::move( InOther.State );
    }
    return *this;
}

/* */

Lumen::FEnvironmentHandle::~FEnvironmentHandle () noexcept
{
    Reset();
}

/* */

void Lumen::FEnvironmentHandle::Reset () noexcept
{
    if ( State.IsValid() )
    {
        static_cast<void>( State->ReleasePublicLease() );
    }
    State.Reset();
}

/* */

Lumen::Bool Lumen::FEnvironmentHandle::IsValid () const noexcept
{
    return State.IsValid();
}

/* */

Lumen::FEnvironmentId Lumen::FEnvironmentHandle::GetId () const noexcept
{
    return State.IsValid() ? State->Id : InvalidEnvironmentId;
}

/**
 * Private
 */

Lumen::FEnvironmentHandle::FEnvironmentHandle ( TSharedPtr<Runtime::Internal::FEnvironmentLeaseState> InState ) noexcept
    : State( std::move( InState ) )
{
    LUMEN_ASSERT( State.IsValid() );
}
