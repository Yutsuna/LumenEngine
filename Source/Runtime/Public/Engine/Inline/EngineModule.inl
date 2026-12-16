/**
 * @file EngineModule.inl
 * @brief Inline forwarding from a Runtime provider to the service bus.
 */

#pragma once

#include <Engine/EngineModule.hpp>

#include <Concepts/IsVoid.hpp>
#include <Errors/RuntimeErrorConversion.hpp>
#include <Services/WorldService.hpp>
#include <Templates/Invoke.hpp>

/**
 * Internal
 */

template <typename TPayload, typename TSelf>
struct Lumen::Runtime::Internal::TModuleBinding final : Lumen::Runtime::Internal::FModuleBinding
{
    using FPayload = TPayload;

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

/* */

/**
 * @struct TRouteBinding
 * @brief Owned {actor ref} pair erased to a raw context for command routing; destroyed on stop, after disconnect.
 */
template <typename TActorType, typename TMessage>
struct Lumen::Runtime::Internal::TRouteBinding final : Lumen::Runtime::Internal::FModuleBinding
{
    using FPayload = TMessage;

    Lumen::TActorRef<TActorType> Actor;

    explicit TRouteBinding ( Lumen::TActorRef<TActorType> InActor ) noexcept : Actor( std::move( InActor ) )
    {
        /* */
    }

    /* */

    static void Invoke ( void *const InErasedBinding, const TMessage &InPayload ) noexcept
    {
        auto *Binding = static_cast<TRouteBinding *>( InErasedBinding );

        /**
         * INFO: Tell only journals (mutex append, optional terminal log): no user callback runs
         *       inside it, so the binding cannot be destroyed mid-invocation by the payload path.
         */
        Binding->Actor.Tell( InPayload );
    }
};

/* */

/**
 * @struct TButtonBinding
 * @brief Owned {self, parameter-less method} pair erased to a raw context for button actions.
 */
template <typename TSelf> struct Lumen::Runtime::Internal::TButtonBinding final : Lumen::Runtime::Internal::FModuleBinding
{
    using FPayload = Lumen::FInputButtonPressed;

    TSelf *Self                        = nullptr;
    void ( TSelf::*Method )() noexcept = nullptr;

    TButtonBinding ( TSelf *const InSelf, void ( TSelf::*const InMethod )() noexcept ) noexcept
        : Self( InSelf ), Method( InMethod )
    {
        /* */
    }

    /* */

    static void Invoke ( void *const InErasedBinding, const FPayload & ) noexcept
    {
        auto *Binding = static_cast<TButtonBinding *>( InErasedBinding );

        /**
         * INFO: Copied before the call for the same reentrant-stop reason as TModuleBinding.
         */
        TSelf *const Self                        = Binding->Self;
        void ( TSelf::*const Method )() noexcept = Binding->Method;
        ::Lumen::Invoke( Method, Self );
    }
};

/**
 * Public
 */

inline Lumen::Runtime::FEngineModule::FEngineModule ( FEngineBus &InBus ) noexcept
    : FEngineModule( InBus,
#if defined( LUMEN_MODULE_NAME )
                     LUMEN_MODULE_NAME
#else
                     "Game"
#endif
      )
{
    /* */
}

/* */

inline Lumen::Runtime::FEngineModule::FEngineModule ( FEngineBus &InBus, const FStringView InName ) noexcept
    : Log( InName ), Bus( &InBus ), Name( InName )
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
    bStarted                    = true;
    TRuntimeResult<void> Result = OnStartImpl();
    if ( not Result ) [[unlikely]]
    {
        /**
         * INFO: A failed start must stay retryable: clearing the latch prevents a second
         *       OnStart from reporting success for a module that never started, and rolling
         *       back tracked subscriptions/bindings prevents a retry from duplicating the
         *       registrations the failed attempt already made.
         */

        bStarted = false;
        Subscriptions.clear();
        Bindings.clear();
        ReleaseInputCapture();
        ReleaseInputRegistrations();
        if ( Bus != nullptr )
        {
            Bus->Detach( Name );
        }
    }
    return Result;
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
    ReleaseInputRegistrations();
    Subscriptions.clear();

    /**
     * INFO: Bindings are destroyed only after disconnect, so no delegate entry can reference them anymore.
     */
    Bindings.clear();

    /**
     * INFO: Released once disconnected, so this module receives none of the resulting publications.
     */
    ReleaseInputCapture();
    if ( Bus != nullptr )
    {
        Bus->Detach( Name );
    }
}

/* */

inline Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineModule::CaptureInput () noexcept
{
    if ( bStopped ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Update, ERuntimeErrorCode::InvalidState, "Input capture requires a live module." );
    }
    LUMEN_TRY( CallService( ::Lumen::Topics::Input::Capture, ::Lumen::FInputCaptureRequest{} ) );
    bHoldsInputCapture = true;

    /**
     * INFO: The publications inside the request may have stopped this module reentrantly.
     */
    if ( bStopped ) [[unlikely]]
    {
        ReleaseInputCapture();
        return RuntimeFailure( ERuntimeStage::Update, ERuntimeErrorCode::InvalidState,
                               "Module was stopped during input capture." );
    }
    return {};
}

/* */

inline void Lumen::Runtime::FEngineModule::ReleaseInputCapture () noexcept
{
    if ( bHoldsInputCapture and Bus != nullptr )
    {
        bHoldsInputCapture = false;
        Bus->Send( ::Lumen::Topics::Input::ReleaseCapture, Lumen::FServiceOwnerRelease{ .Owner = FString( Name ) } );
    }
}

/* */

inline void Lumen::Runtime::FEngineModule::TrackBinding ( FSubscription InSubscription,
                                                          TUniquePtr<Internal::FModuleBinding> InBinding ) noexcept
{
    /**
     * INFO: The retained replay may have stopped this module reentrantly; a stopped module is already detached
     *       (a later OnStop is a no-op), so the new subscription must be disconnected and discarded, not stored.
     *       Disconnect first, then let the binding parameter die.
     */
    if ( bStopped ) [[unlikely]]
    {
        InSubscription.Reset();
        return;
    }
    Subscriptions.emplace_back( std::move( InSubscription ) );
    Bindings.emplace_back( std::move( InBinding ) );
}

/* */

template <typename TBinding, typename TTopic>
void Lumen::Runtime::FEngineModule::SubscribeBound ( TUniquePtr<TBinding> InBinding,
                                                     void ( *InInvoke )( void *, const typename TBinding::FPayload & ) noexcept,
                                                     const TTopic &InTopic,
                                                     const EBusTopicNeed InNeed ) noexcept
{
    TBinding *const Erased     = InBinding.Get();
    FSubscription Subscription = Bus->Subscribe(
        InTopic, TDelegateCallback<const typename TBinding::FPayload &>{ .Context = Erased, .Function = InInvoke }, Name,
        InNeed );
    TrackBinding( std::move( Subscription ), std::move( InBinding ) );
}

/* */

inline void Lumen::Runtime::FEngineModule::ReleaseInputRegistrations () noexcept
{
    /**
     * INFO: Fire-and-forget on purpose: the provider is stopped after its clients in the runtime
     *       composition, and when it is already gone the drop is counted at most once by the bus.
     */
    if ( RegisteredInputActions > 0U and Bus != nullptr )
    {
        Bus->Send( ::Lumen::Topics::Input::UnregisterOwner, Lumen::FServiceOwnerRelease{ .Owner = FString( Name ) } );
        RegisteredInputActions = 0U;
    }
}

/* */

template <typename TPayload> void Lumen::Runtime::FEngineModule::Advertise ( const TBusEventTopic<TPayload> &InTopic ) noexcept
{
    Bus->Advertise( InTopic, Name );
}

/* */

template <typename TPayload> void Lumen::Runtime::FEngineModule::Advertise ( const TBusCommandTopic<TPayload> &InTopic ) noexcept
{
    Bus->Advertise( InTopic, Name );
}

/* */

template <typename TPayload>
void Lumen::Runtime::FEngineModule::Advertise ( const TBusEventTopic<TPayload> &InTopic, const TPayload &InInitialValue ) noexcept
{
    Advertise( InTopic );
    Publish( InTopic, InInitialValue );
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

    using FBinding = Lumen::Runtime::Internal::TModuleBinding<TPayload, TSelf>;
    SubscribeBound( MakeUnique<FBinding>( InSelf, InMethod ), &FBinding::Invoke, InTopic, InNeed );
}

/* */

template <typename TPayload, typename TSelf>
void Lumen::Runtime::FEngineModule::Subscribe ( const TBusCommandTopic<TPayload> &InTopic,
                                                TSelf *const InSelf,
                                                void ( TSelf::*const InMethod )( const TPayload & ) noexcept,
                                                const EBusTopicNeed InNeed ) noexcept
{
    LUMEN_ASSERT( InSelf != nullptr and InMethod != nullptr );
    if ( InSelf == nullptr or InMethod == nullptr or bStopped ) [[unlikely]]
    {
        return;
    }

    using FBinding = Lumen::Runtime::Internal::TModuleBinding<TPayload, TSelf>;
    SubscribeBound( MakeUnique<FBinding>( InSelf, InMethod ), &FBinding::Invoke, InTopic, InNeed );
}

/* */

template <typename TRequest>
Lumen::Runtime::TRuntimeResult<Lumen::Bool>
Lumen::Runtime::FEngineModule::RegisterInputAction ( const TBusRequestTopic<TRequest, TRuntimeResult<void>> &InTopic,
                                                     const TRequest &InRequest,
                                                     const EBusTopicNeed InNeed ) noexcept
{
    TExpected<TRuntimeResult<void>, EBusError> Transport =
        Bus->Request( InTopic, InRequest, FBusRequestContext{ .Caller = Name } );
    if ( not Transport )
    {
        if ( Transport.Error() == EBusError::NoResponder and InNeed == EBusTopicNeed::Optional )
        {
            return false;
        }
        FString Message{ InTopic.Name.data(), InTopic.Name.size() };
        Message += ": ";
        Message += Transport.Error() == EBusError::NoResponder ? "no Input provider is registered." : "payload mismatch.";
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::ServiceUnavailable, std::move( Message ) );
    }
    if ( not *Transport )
    {
        return MakeUnexpected<FRuntimeError>( std::move( *Transport ).Error() );
    }
    return true;
}

/* */

template <typename TSelf>
Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::FEngineModule::Subscribe ( const Lumen::FInputAxis2DAction &InAction,
                                           TSelf *const InSelf,
                                           void ( TSelf::*const InMethod )( const Lumen::FInputAxis2D & ) noexcept,
                                           const EBusTopicNeed InNeed ) noexcept
{
    LUMEN_ASSERT( InSelf != nullptr and InMethod != nullptr );
    if ( InSelf == nullptr or InMethod == nullptr or bStopped ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Input axis subscription requires a live module and a valid handler." );
    }

    /**
     * INFO: Registration first, subscription second: a collision leaves nothing behind, and the
     *       provider's neutral Latest publication replays into the subscription created below.
     *       The counter is incremented before subscribing so a reentrant stop during that replay
     *       releases the registration through the normal OnStop path.
     */
    LUMEN_EXPECT( bRegistered, RegisterInputAction( ::Lumen::Topics::Input::RegisterAxis, InAction, InNeed ) );
    if ( bRegistered )
    {
        ++RegisteredInputActions;
    }

    /**
     * INFO: The provider's neutral publication inside Request may have stopped this module
     *       reentrantly, when the counter was still zero and Release could not fire: release
     *       the just-made registration now and subscribe nothing.
     */
    if ( bStopped ) [[unlikely]]
    {
        ReleaseInputRegistrations();
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Module was stopped during input axis registration." );
    }

    const TBusEventTopic<Lumen::FInputAxis2D> Topic{ .Name = InAction.Name, .Retention = EBusTopicRetention::Latest };
    using FBinding = Lumen::Runtime::Internal::TModuleBinding<Lumen::FInputAxis2D, TSelf>;
    SubscribeBound( MakeUnique<FBinding>( InSelf, InMethod ), &FBinding::Invoke, Topic, InNeed );

    if ( bStopped ) [[unlikely]]
    {
        /**
         * INFO: The retained replay stopped this module reentrantly: OnStop already released the
         *       registration counted above and TrackBinding discarded the subscription.
         */
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Module was stopped during input axis subscription replay." );
    }
    return {};
}

/* */

template <typename TSelf>
Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineModule::Subscribe ( const Lumen::FInputButtonAction &InAction,
                                                                                TSelf *const InSelf,
                                                                                void ( TSelf::*const InMethod )() noexcept,
                                                                                const EBusTopicNeed InNeed ) noexcept
{
    LUMEN_ASSERT( InSelf != nullptr and InMethod != nullptr );
    if ( InSelf == nullptr or InMethod == nullptr or bStopped ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Input button subscription requires a live module and a valid handler." );
    }

    /**
     * INFO: Same register-first contract as the axis overload; button topics retain nothing, so
     *       no replay can stop the module here: the count still precedes the subscription.
     */
    LUMEN_EXPECT( bRegistered, RegisterInputAction( ::Lumen::Topics::Input::RegisterButton, InAction, InNeed ) );
    if ( bRegistered )
    {
        ++RegisteredInputActions;
    }
    if ( bStopped ) [[unlikely]]
    {
        ReleaseInputRegistrations();
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Module was stopped during input button registration." );
    }

    const TBusEventTopic<Lumen::FInputButtonPressed> Topic{ .Name = InAction.Name };
    using FBinding = Lumen::Runtime::Internal::TButtonBinding<TSelf>;
    SubscribeBound( MakeUnique<FBinding>( InSelf, InMethod ), &FBinding::Invoke, Topic, InNeed );

    if ( bStopped ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Module was stopped during input button subscription." );
    }
    return {};
}

/* */

template <typename TMessage, typename TActorType>
void Lumen::Runtime::FEngineModule::Route ( const TBusCommandTopic<TMessage> &InTopic,
                                            const Lumen::TActorRef<TActorType> &InActor,
                                            const EBusTopicNeed InNeed ) noexcept
{
    static_assert( Lumen::Concepts::CMessageListed<TActorType, TMessage>,
                   "FEngineModule::Route: TActorType does not list TMessage in its Messages." );

    if ( bStopped ) [[unlikely]]
    {
        return;
    }

    using FBinding = Lumen::Runtime::Internal::TRouteBinding<TActorType, TMessage>;
    SubscribeBound( MakeUnique<FBinding>( InActor ), &FBinding::Invoke, InTopic, InNeed );
}

/* */

template <typename TActorType, typename TEvent>
void Lumen::Runtime::FEngineModule::Relay ( const Lumen::TActorRef<TActorType> &InActor,
                                            const TBusEventTopic<TEvent> &InTopic ) noexcept
{
    static_assert( Lumen::Concepts::CEventListed<TActorType, TEvent>,
                   "FEngineModule::Relay: TActorType does not list TEvent in its Events." );

    if ( bStopped ) [[unlikely]]
    {
        return;
    }
    Bus->Relay( InActor, InTopic, Name );
}

/* */

template <typename TRequest, typename TReply, typename TSelf>
void Lumen::Runtime::FEngineModule::Respond ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                                              TSelf *InSelf,
                                              TReply ( TSelf::*InMethod )( const FBusRequestContext &,
                                                                           const TRequest & ) ) noexcept
{
    LUMEN_ASSERT( InSelf != nullptr and InMethod != nullptr );
    if ( InSelf == nullptr or InMethod == nullptr or bStopped ) [[unlikely]]
    {
        return;
    }

    Subscriptions.emplace_back( Bus->Respond(
        InTopic, [InSelf, InMethod] ( const FBusRequestContext &InContext, const TRequest &InRequest ) noexcept -> TReply
    {
        return Invoke( InMethod, InSelf, InContext, InRequest );
    }, Name ) );
}

/* */

template <typename TPayload>
void Lumen::Runtime::FEngineModule::Publish ( const TBusEventTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept
{
    /**
     * INFO: Publishing implies advertising (idempotent per owner on the bus).
     */
    Bus->Advertise( InTopic, Name );
    Bus->Publish( InTopic, InValue );
}

/* */

template <typename TPayload>
void Lumen::Runtime::FEngineModule::Send ( const TBusCommandTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept
{
    /**
     * INFO: Sending implies advertising (idempotent per owner on the bus).
     */
    Bus->Advertise( InTopic, Name );
    Bus->Send( InTopic, InValue );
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
    return Bus->Request( InTopic, InRequest, FBusRequestContext{ .Caller = Name } );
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
