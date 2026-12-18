/**
 * @file EngineModule.inl
 * @brief Inline forwarding from a Runtime provider to the service bus.
 */

#pragma once

#include <Engine/EngineModule.hpp>

#include <Algo/Any.hpp>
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
    : NameStorage( InName ), Log( static_cast<FStringView>( NameStorage ) ), Bus( &InBus ), Name( NameStorage )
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
        ReleaseProviderRegistrations();
        Bindings.clear();
        if ( Bus != nullptr )
        {
            Bus->Detach( Name );
        }
    }
    return Result;
}

/* */

inline Lumen::FStringView Lumen::Runtime::FEngineModule::GetName () const noexcept
{
    return Name;
}

/* */

inline void Lumen::Runtime::FEngineModule::Abandon () noexcept
{
    Bus = nullptr;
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
     * INFO: Released once disconnected, so this module receives none of the resulting publications.
     */
    ReleaseProviderRegistrations();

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

inline Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineModule::CaptureInput () noexcept
{
    LUMEN_TRY( RegisterWithProvider( ::Lumen::Topics::Input::Capture, ::Lumen::FInputCaptureRequest{},
                                     ::Lumen::Topics::Input::ReleaseCapture, EBusTopicNeed::Required ) );
    return {};
}

/* */

inline void Lumen::Runtime::FEngineModule::ReleaseInputCapture () noexcept
{
    ReleaseProviderRegistration( ::Lumen::Topics::Input::ReleaseCapture.Name );
}

/* */

inline Lumen::Runtime::FEngineModule::FProviderScope::FProviderScope ( FEngineModule &InModule ) noexcept : Module( &InModule )
{
    /* */
}

/* */

inline Lumen::Runtime::FEngineModule::FProviderScope Lumen::Runtime::FEngineModule::GetProviderScope () noexcept
{
    return FProviderScope( *this );
}

/* */

inline void Lumen::Runtime::FEngineModule::FProviderScope::Release (
    const TBusCommandTopic<Lumen::FServiceOwnerRelease> &InReleaseTopic ) noexcept
{
    Module->ReleaseProviderRegistration( InReleaseTopic.Name );
}

/* */

template <typename TRequest>
Lumen::Runtime::TRuntimeResult<Lumen::Bool>
Lumen::Runtime::FEngineModule::FProviderScope::Register ( const TBusRequestTopic<TRequest, TRuntimeResult<void>> &InTopic,
                                                          const TRequest &InRequest,
                                                          const TBusCommandTopic<Lumen::FServiceOwnerRelease> &InReleaseTopic,
                                                          const EBusTopicNeed InNeed,
                                                          TUniquePtr<Internal::FModuleBinding> InContext ) noexcept
{
    LUMEN_EXPECT( bRegistered, Module->RegisterWithProvider( InTopic, InRequest, InReleaseTopic, InNeed ) );
    if ( bRegistered )
    {
        Module->Bindings.emplace_back( std::move( InContext ) );
    }
    return bRegistered;
}

/* */

inline void Lumen::Runtime::FEngineModule::AdoptSubscription ( FSubscription InSubscription ) noexcept
{
    /**
     * INFO: A stopped module is already detached (a later OnStop is a no-op): a subscription made
     *       across a reentrant stop must be disconnected, not stored.
     */
    if ( bStopped ) [[unlikely]]
    {
        InSubscription.Reset();
        return;
    }
    Subscriptions.emplace_back( std::move( InSubscription ) );
}

/* */

inline void Lumen::Runtime::FEngineModule::TrackBinding ( FSubscription InSubscription,
                                                          TUniquePtr<Internal::FModuleBinding> InBinding ) noexcept
{
    /**
     * INFO: The retained replay may have stopped this module reentrantly. Adopting then disconnects
     *       the subscription before the binding parameter dies.
     */
    const Bool bLive = not bStopped;
    AdoptSubscription( std::move( InSubscription ) );
    if ( bLive ) [[likely]]
    {
        Bindings.emplace_back( std::move( InBinding ) );
    }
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

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::FEngineModule::MakeTransportError ( const FStringView InTopicName,
                                                                                         const EBusError InError ) noexcept
{
    /**
     * INFO: Transport failures carry no topic context of their own; name the requested service
     *       so a wiring gap is diagnosable from the message alone.
     */
    FRuntimeError Converted = ConvertError( Lumen::Internal::TErrorTag<FRuntimeError>{}, InError );
    FString Message{ InTopicName.data(), InTopicName.size() };
    Message += ": ";
    Message += Converted.Message;
    Converted.Message = std::move( Message );
    return Converted;
}

/* */

inline void Lumen::Runtime::FEngineModule::ReleaseProviderRegistration ( const FStringView InReleaseTopic ) noexcept
{
    /**
     * INFO: Fire-and-forget on purpose: providers stop after their clients in the runtime
     *       composition, and when one is already gone the drop is counted at most once by the bus.
     */
    if ( Bus != nullptr and std::erase( PendingReleaseTopics, InReleaseTopic ) > 0ULL )
    {
        Bus->Send( TBusCommandTopic<Lumen::FServiceOwnerRelease>{ .Name = InReleaseTopic },
                   Lumen::FServiceOwnerRelease{ .Owner = FString( Name ) } );
    }
}

/* */

inline void Lumen::Runtime::FEngineModule::ReleaseProviderRegistrations () noexcept
{
    while ( Bus != nullptr and not PendingReleaseTopics.empty() )
    {
        ReleaseProviderRegistration( PendingReleaseTopics.front() );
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
Lumen::Runtime::FEngineModule::RegisterWithProvider ( const TBusRequestTopic<TRequest, TRuntimeResult<void>> &InTopic,
                                                      const TRequest &InRequest,
                                                      const TBusCommandTopic<Lumen::FServiceOwnerRelease> &InReleaseTopic,
                                                      const EBusTopicNeed InNeed ) noexcept
{
    const auto StoppedFailure = [&InTopic] () noexcept
    {
        FString Message{ InTopic.Name.data(), InTopic.Name.size() };
        Message += ": registration requires a live module.";
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState, std::move( Message ) );
    };
    if ( bStopped ) [[unlikely]]
    {
        return StoppedFailure();
    }

    TExpected<TRuntimeResult<void>, EBusError> Transport = Request( InTopic, InRequest );
    if ( not Transport ) [[unlikely]]
    {
        if ( Transport.Error() == EBusError::NoResponder and InNeed == EBusTopicNeed::Optional )
        {
            return false;
        }
        return MakeUnexpected<FRuntimeError>( MakeTransportError( InTopic.Name, Transport.Error() ) );
    }
    LUMEN_TRY( std::move( *Transport ) );

    if ( not Algo::AnyOf( PendingReleaseTopics, [&InReleaseTopic] ( const FStringView InPending ) noexcept -> Bool
    {
        return InPending == InReleaseTopic.Name;
    } ) )
    {
        PendingReleaseTopics.push_back( InReleaseTopic.Name );
    }

    /**
     * INFO: The provider's publications inside the request may have stopped this module
     *       reentrantly, before the release was owed: give the registration back at once.
     */
    if ( bStopped ) [[unlikely]]
    {
        ReleaseProviderRegistration( InReleaseTopic.Name );
        return StoppedFailure();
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
     */
    LUMEN_TRY(
        RegisterWithProvider( ::Lumen::Topics::Input::RegisterAxis, InAction, ::Lumen::Topics::Input::UnregisterOwner, InNeed ) );

    const TBusEventTopic<Lumen::FInputAxis2D> Topic{ .Name = InAction.Name, .Retention = EBusTopicRetention::Latest };
    using FBinding = Lumen::Runtime::Internal::TModuleBinding<Lumen::FInputAxis2D, TSelf>;
    SubscribeBound( MakeUnique<FBinding>( InSelf, InMethod ), &FBinding::Invoke, Topic, InNeed );

    if ( bStopped ) [[unlikely]]
    {
        /**
         * INFO: The retained replay stopped this module reentrantly: OnStop already released the
         *       registration made above and TrackBinding discarded the subscription.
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
     * INFO: Same register-first contract as the axis overload.
     */
    LUMEN_TRY( RegisterWithProvider( ::Lumen::Topics::Input::RegisterButton, InAction, ::Lumen::Topics::Input::UnregisterOwner,
                                     InNeed ) );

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
    Bus->Withdraw( InTopic, Name );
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
        return MakeUnexpected<FRuntimeError>( MakeTransportError( InTopic.Name, Transport.Error() ) );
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
