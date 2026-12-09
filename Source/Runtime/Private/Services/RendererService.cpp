/**
 * @file RendererService.cpp
 * @brief Copyable lease and deferred-closure implementation of the Renderer service session.
 */

#include <Services/RendererService.hpp>

#include <Engine/Modules/EngineRenderSessionState.hpp>

/**
 * Private
 */

void Lumen::Runtime::Internal::FRenderSessionState::RetainPublicLease () noexcept
{
    PublicLeases.fetch_add( 1ULL, std::memory_order_relaxed );
}

/* */

void Lumen::Runtime::Internal::FRenderSessionState::ReleasePublicLease () noexcept
{
    const UInt64 PreviousCount = PublicLeases.fetch_sub( 1ULL, std::memory_order_acq_rel );
    LUMEN_ASSERT( PreviousCount > 0ULL );
    if ( PreviousCount == 1ULL )
    {
        RequestClose();
    }
}

/* */

void Lumen::Runtime::Internal::FRenderSessionState::RequestClose () noexcept
{
    bCloseRequested.store( true, std::memory_order_release );
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FRenderSessionState::IsCloseRequested () const noexcept
{
    return bCloseRequested.load( std::memory_order_acquire );
}

/**
 * Public
 */

Lumen::FRenderSession::FRenderSession ( TSharedPtr<Runtime::Internal::FRenderSessionState> InState ) noexcept
    : State( std::move( InState ) )
{
    State->RetainPublicLease();
}

/* */

Lumen::FRenderSession::FRenderSession ( const FRenderSession &InOther ) noexcept : State( InOther.State )
{
    if ( State.IsValid() )
    {
        State->RetainPublicLease();
    }
}

/* */

Lumen::FRenderSession::FRenderSession ( FRenderSession &&InOther ) noexcept : State( std::move( InOther.State ) )
{
    /* */
}

/* */

Lumen::FRenderSession &Lumen::FRenderSession::operator=( const FRenderSession &InOther ) noexcept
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

Lumen::FRenderSession &Lumen::FRenderSession::operator=( FRenderSession &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = std::move( InOther.State );
    }
    return *this;
}

/* */

Lumen::FRenderSession::~FRenderSession () noexcept
{
    Reset();
}

/* */

void Lumen::FRenderSession::Reset () noexcept
{
    if ( State.IsValid() )
    {
        State->ReleasePublicLease();
    }
    State.Reset();
}

/* */

Lumen::Bool Lumen::FRenderSession::IsActive () const noexcept
{
    return State.IsValid() and not State->IsCloseRequested() and State->Renderer.IsRunning();
}
