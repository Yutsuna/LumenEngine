/**
 * @file RendererService.cpp
 * @brief RAII implementation of the Renderer service session handle.
 */

#include <Services/RendererService.hpp>

#include <Engine/Modules/EngineRenderSessionState.hpp>
#include <Engine/Modules/EngineRendererModule.hpp>

/**
 * Public
 */

Lumen::FRenderSession::FRenderSession ( TSharedPtr<Runtime::Internal::FRenderSessionState> InState ) noexcept
    : State( std::move( InState ) )
{
    /* */
}

/* */

Lumen::FRenderSession::FRenderSession ( FRenderSession &&InOther ) noexcept : State( std::move( InOther.State ) )
{
    /* */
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
    if ( State.IsValid() and State->Owner != nullptr )
    {
        State->Owner->CloseSession( *State );
    }
    State.Reset();
}

/* */

Lumen::Bool Lumen::FRenderSession::IsActive () const noexcept
{
    return State.IsValid() and State->Renderer.IsValid() and State->Renderer->IsRunning();
}
