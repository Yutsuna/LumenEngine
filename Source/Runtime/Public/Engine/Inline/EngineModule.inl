/**
 * @file EngineModule.inl
 * @brief Inline forwarding from a Runtime provider to the service bus.
 */

#pragma once

#include <Engine/EngineModule.hpp>

#include <Concepts/IsVoid.hpp>
#include <Errors/RuntimeErrorConversion.hpp>
#include <Templates/Invoke.hpp>

/**
 * Internal
 */

template <typename TPayload, typename TSelf>
struct Lumen::Runtime::Internal::TModuleBinding final : Lumen::Runtime::Internal::FModuleBinding
{
    TSelf *Self                                          = nullptr;
    void ( TSelf::*Method )( const TPayload & ) noexcept = nullptr;

    TModuleBinding ( TSelf *const InSelf, void ( TSelf::*const InMethod )( const TPayload & ) noexcept ) noexcept
        : Self( InSelf ), Method( InMethod )
    {
        /* */
    }

    /* */

    static void Invoke ( void *const InErasedBinding, const TPayload &InPayload ) noexcept
    {
        auto *Binding = static_cast<TModuleBinding *>( InErasedBinding );

        /**
         * INFO: Copied before the call: the handler may stop its module, destroying this binding
         *       mid-invocation; the locals stay valid and nothing is read from the binding afterwards.
         */
        TSelf *const Self                                          = Binding->Self;
        void ( TSelf::*const Method )( const TPayload & ) noexcept = Binding->Method;
        ::Lumen::Invoke( Method, Self, InPayload );
    }
};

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

    /**
     * INFO: Bindings are destroyed only after disconnect, so no delegate entry can reference them anymore.
     */
    Bindings.clear();
    if ( Bus != nullptr )
    {
        Bus->Detach( Name );
    }
}

/* */

template <typename TPayload> void Lumen::Runtime::FEngineModule::Advertise ( const TBusEventTopic<TPayload> &InTopic ) noexcept
{
    Bus->Advertise( InTopic, Name );
}

/* */

template <typename TPayload, typename TSelf>
void Lumen::Runtime::FEngineModule::Subscribe ( const TBusEventTopic<TPayload> &InTopic,
                                                TSelf *const InSelf,
                                                void ( TSelf::*const InMethod )( const TPayload & ) noexcept,
                                                const EBusTopicNeed InNeed ) noexcept
{
    LUMEN_ASSERT( InSelf != nullptr and InMethod != nullptr );
    if ( InSelf == nullptr or InMethod == nullptr or bStopped ) [[unlikely]]
    {
        return;
    }

    /**
     * INFO: The binding outlives the retained-value replay inside Bus->Subscribe (local owner, then stored below)
     *       and every later publication, until OnStop disconnects the subscription and clears Bindings.
     */
    using FBinding             = Lumen::Runtime::Internal::TModuleBinding<TPayload, TSelf>;
    auto Binding               = MakeUnique<FBinding>( InSelf, InMethod );
    FBinding *Erased           = Binding.Get();
    FSubscription Subscription = Bus->Subscribe( InTopic,
                                                 TDelegateCallback<const TPayload &>{
                                                     .Context  = Erased,
                                                     .Function = &FBinding::Invoke,
                                                 },
                                                 Name, InNeed );

    /**
     * INFO: The retained replay may have stopped this module reentrantly; a stopped module is already detached
     *       (a later OnStop is a no-op), so the new subscription must be disconnected and discarded, not stored.
     *       Disconnect first, then let the local binding die.
     */
    if ( bStopped ) [[unlikely]]
    {
        Subscription.Reset();
        return;
    }
    Subscriptions.emplace_back( std::move( Subscription ) );
    Bindings.emplace_back( std::move( Binding ) );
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
void Lumen::Runtime::FEngineModule::Publish ( const TBusEventTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept
{
    Bus->Publish( InTopic, InValue );
}

/* */

template <typename TPayload> void Lumen::Runtime::FEngineModule::Withdraw ( const TBusEventTopic<TPayload> &InTopic ) noexcept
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

/* */

template <typename TRequest, typename TReplyValue, typename EReply>
Lumen::Runtime::TRuntimeResult<TReplyValue>
Lumen::Runtime::FEngineModule::CallService ( const TBusRequestTopic<TRequest, Lumen::TExpected<TReplyValue, EReply>> &InTopic,
                                             const TRequest &InRequest ) noexcept
{
    TExpected<TExpected<TReplyValue, EReply>, EBusError> Transport = Request( InTopic, InRequest );
    if ( not Transport ) [[unlikely]]
    {
        FRuntimeError Converted = ConvertError( Lumen::Internal::TErrorTag<FRuntimeError>{}, Transport.Error() );

        /**
         * INFO: Transport failures carry no topic context of their own; name the
         *       requested service so a wiring gap is diagnosable from the message alone.
         */
        FString Message{ InTopic.Name.data(), InTopic.Name.size() };
        Message += ": ";
        Message += Converted.Message;
        Converted.Message = std::move( Message );
        return MakeUnexpected<FRuntimeError>( std::move( Converted ) );
    }

    /**
     * INFO: The transport reply is flattened into `FRuntimeError` via `ConvertError`.
     */

    TExpected<TReplyValue, EReply> Reply = std::move( *Transport );

    LUMEN_EXPECT( InnerValue, std::move( Reply ) );

    if constexpr ( Lumen::Concepts::CIsVoid<TReplyValue> )
    {
        return {};
    }
    else
    {
        return std::move( InnerValue );
    }
}
