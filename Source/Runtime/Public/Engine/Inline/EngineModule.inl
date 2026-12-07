/**
 * @file EngineModule.inl
 * @brief Inline forwarding from a Runtime provider to the service bus.
 */

#pragma once

#include <Engine/EngineModule.hpp>

#include <Templates/Invoke.hpp>

/**
 * Public
 */

inline Lumen::Runtime::FEngineModule::FEngineModule ( FEngineBus &InBus, const FStringView InName ) noexcept
    : Bus( &InBus ), Name( InName )
{
    /* */
}

/* */

inline Lumen::Runtime::FEngineModule::~FEngineModule () noexcept
{
    OnStop();
}

/* */

inline Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineModule::OnStart () noexcept
{
    if ( bStopped ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "A Runtime module cannot be restarted after stop." );
    }
    if ( bStarted )
    {
        return {};
    }
    bStarted = true;
    return OnStartImpl();
}

/* */

inline void Lumen::Runtime::FEngineModule::OnStopImpl () noexcept
{
    /* */
}

/* */

inline void Lumen::Runtime::FEngineModule::OnStop () noexcept
{
    if ( bStopped )
    {
        return;
    }
    bStopped = true;
    OnStopImpl();
    Subscriptions.clear();
    if ( Bus != nullptr )
    {
        Bus->Detach( Name );
    }
}

/* */

template <typename TPayload> void Lumen::Runtime::FEngineModule::Advertise ( const TBusTopic<TPayload> &InTopic ) noexcept
{
    Bus->Advertise( InTopic, Name );
}

/* */

template <auto InMethod, typename TPayload, typename TSelf>
void Lumen::Runtime::FEngineModule::Subscribe ( const TBusTopic<TPayload> &InTopic,
                                                TSelf *InSelf,
                                                const EBusTopicNeed InNeed ) noexcept
{
    Subscriptions.emplace_back( Bus->Subscribe<InMethod>( InTopic, InSelf, Name, InNeed ) );
}

/* */

template <typename TRequest, typename TReply, typename TSelf>
void Lumen::Runtime::FEngineModule::Respond ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                                              TSelf *InSelf,
                                              TReply ( TSelf::*InMethod )( const TRequest & ) ) noexcept
{
    Subscriptions.emplace_back( Bus->Respond( InTopic, [InSelf, InMethod] ( const TRequest &InRequest ) noexcept -> TReply
    {
        return Invoke( InMethod, InSelf, InRequest );
    }, Name ) );
}

/* */

template <typename TPayload>
void Lumen::Runtime::FEngineModule::Publish ( const TBusTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept
{
    Bus->Publish( InTopic, InValue );
}

/* */

template <typename TPayload> void Lumen::Runtime::FEngineModule::Withdraw ( const TBusTopic<TPayload> &InTopic ) noexcept
{
    Bus->Withdraw( InTopic );
}

/* */

template <typename TRequest, typename TReply>
Lumen::TExpected<TReply, Lumen::Runtime::EBusError>
Lumen::Runtime::FEngineModule::Request ( const TBusRequestTopic<TRequest, TReply> &InTopic, const TRequest &InRequest ) noexcept
{
    return Bus->Request( InTopic, InRequest );
}
