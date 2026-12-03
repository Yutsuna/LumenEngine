/**
 * @file EngineModule.inl
 * @brief Inline implementation of the FEngineModule class.
 */

#pragma once

#include <Engine/EngineModule.hpp>

/**
 * Public
 */

Lumen::Runtime::FEngineModule::FEngineModule ( FEngineBus &InBus, FStringView InName ) noexcept : Bus( &InBus ), Name( InName )
{
    /* */
}

Lumen::Runtime::FEngineModule::~FEngineModule () noexcept
{
    Subscriptions.Reset();
    Bus->Detach( Name );
}

void Lumen::Runtime::FEngineModule::OnStop () noexcept
{
    Subscriptions.Reset();
}

/**
 * Protected
 */

template <typename TPayload> void Lumen::Runtime::FEngineModule::Advertise ( const TBusTopic<TPayload> &InTopic ) noexcept
{
    Bus->Advertise( InTopic, Name );
}

template <typename TPayload, typename TSelf>
void Lumen::Runtime::FEngineModule::Subscribe ( const TBusTopic<TPayload> &InTopic,
                                                TSelf *InSelf,
                                                void ( TSelf::*InMethod )( const TPayload & ),
                                                EBusTopicNeed InNeed ) noexcept
{
    Subscriptions.Add( Bus->Subscribe( InTopic, [InSelf, InMethod] ( const TPayload &InValue )
    {
        ( InSelf->*InMethod )( InValue );
    }, Name, InNeed ) );
}

template <typename TRequest, typename TReply, typename TSelf>
void Lumen::Runtime::FEngineModule::Respond ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                                              TSelf *InSelf,
                                              TReply ( TSelf::*InMethod )( const TRequest & ) ) noexcept
{
    Subscriptions.Add( Bus->Respond( InTopic, [InSelf, InMethod] ( const TRequest &InRequest ) -> TReply
    {
        return ( InSelf->*InMethod )( InRequest );
    }, Name ) );
}

template <typename TPayload>
Lumen::UInt32 Lumen::Runtime::FEngineModule::Publish ( const TBusTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept
{
    return Bus->Publish( InTopic, InValue );
}

template <typename TPayload> void Lumen::Runtime::FEngineModule::Withdraw ( const TBusTopic<TPayload> &InTopic ) noexcept
{
    Bus->Withdraw( InTopic );
}

template <typename TRequest, typename TReply>
Lumen::TExpected<TReply, Lumen::Runtime::EBusError>
Lumen::Runtime::FEngineModule::Request ( const TBusRequestTopic<TRequest, TReply> &InTopic, const TRequest &InRequest ) noexcept
{
    return Bus->Request( InTopic, InRequest );
}
