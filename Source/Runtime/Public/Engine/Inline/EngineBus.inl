/**
 * @file EngineBus.inl
 * @brief Inline implementation of the typed Runtime bus.
 */

#pragma once

#include <Actor/ActorMessage.hpp>
#include <Concepts/IsVoid.hpp>
#include <Engine/EngineBus.hpp>
#include <Templates/Hash.hpp>
#include <Templates/Invoke.hpp>

inline Lumen::USize std::hash<Lumen::Runtime::Internal::FActorEventCacheKey>::operator()(
    const Lumen::Runtime::Internal::FActorEventCacheKey &InKey ) const noexcept
{
    return static_cast<Lumen::USize>(
        Lumen::FHash::HashCombine( Lumen::FHash::Mix64( static_cast<Lumen::UInt64>( InKey.SlotIndex ) ), InKey.EventId ) );
}

/**
 * Internal
 */

template <typename TPayload> Lumen::UInt64 Lumen::Runtime::Internal::GetBusTypeToken () noexcept
{
    return FHash::TypeHash<TPayload>();
}

/* */

template <auto InFunction, typename TPayload, typename TContext>
void Lumen::Runtime::Internal::InvokeBusFunction ( void *InContext, const TPayload &InPayload ) noexcept
{
    Invoke( InFunction, static_cast<TContext *>( InContext ), InPayload );
}

/* */

/**
 * @struct TRelayBinding
 * @brief Relay binding owning one event topic; publishes checked event payloads on it.
 */
template <typename TEvent> struct Lumen::Runtime::Internal::TRelayBinding final : Lumen::Runtime::Internal::FRelayBinding
{
    Lumen::Runtime::FEngineBus *Bus = nullptr;
    Lumen::Runtime::TBusEventTopic<TEvent> Topic;

    TRelayBinding ( Lumen::Runtime::FEngineBus *InBus, const Lumen::Runtime::TBusEventTopic<TEvent> &InTopic ) noexcept
        : Bus( InBus ), Topic( InTopic )
    {
        /* */
    }

    /* */

    void PublishEvent ( const Lumen::FMessage &InEvent ) const noexcept override
    {
        /**
         * INFO: Checked extraction only: a forged or misrouted drain entry (same sender and
         *       type family, wrong size) is skipped here instead of being reinterpreted.
         */
        if ( const TOptional<TEvent> Payload = InEvent.GetEvent<TEvent>() )
        {
            Bus->Publish( Topic, *Payload );
        }
    }
};

/**
 * TBusRequestState
 */

template <typename TRequest, typename TReply, typename TCallback>
Lumen::Runtime::Internal::TBusRequestState<TRequest, TReply, TCallback>::TBusRequestState ( TCallback InCallback ) noexcept
    : Callback( std::move( InCallback ) )
{
    /* */
}

/* */

template <typename TRequest, typename TReply, typename TCallback>
void Lumen::Runtime::Internal::TBusRequestState<TRequest, TReply, TCallback>::InvokeCallback (
    void *InErasedContext, const FBusRequestContext &InContext, const TRequest &InRequest, TOptional<TReply> &OutReply ) noexcept
{
    TBusRequestState *Self = static_cast<TBusRequestState *>( InErasedContext );
    OutReply.Emplace( Self->Callback( InContext, InRequest ) );
}

/* */

template <typename TRequest, typename TReply, typename TCallback>
Lumen::FSubscription Lumen::Runtime::Internal::TBusRequestState<TRequest, TReply, TCallback>::MakeSubscription () noexcept
{
    return Subscribers.Subscribe( TDelegateCallback<const FBusRequestContext &, const TRequest &, TOptional<TReply> &>{
        .Context  = this,
        .Function = &TBusRequestState::InvokeCallback,
    } );
}

/* */

template <typename TRequest, typename TReply, typename TCallback>
Lumen::Bool Lumen::Runtime::Internal::TBusRequestState<TRequest, TReply, TCallback>::Invoke (
    const void *InRequest, void *OutReply, const FBusRequestContext &InContext ) noexcept
{
    TOptional<TReply> Reply;
    ++DispatchDepth;
    Subscribers.Broadcast( InContext, *static_cast<const TRequest *>( InRequest ), Reply );
    --DispatchDepth;
    if ( not Reply.HasValue() ) [[unlikely]]
    {
        return false;
    }
    ::new ( OutReply ) TReply( std::move( *Reply ) );
    return true;
}

/* */

template <typename TRequest, typename TReply, typename TCallback>
Lumen::Bool Lumen::Runtime::Internal::TBusRequestState<TRequest, TReply, TCallback>::HasResponder () const noexcept
{
    return Subscribers.Count() != 0ULL;
}

/**
 * TBusRequestState<TRequest, void, TCallback>
 */

template <typename TRequest, typename TCallback>
Lumen::Runtime::Internal::TBusRequestState<TRequest, void, TCallback>::TBusRequestState ( TCallback InCallback ) noexcept
    : Callback( std::move( InCallback ) )
{
    /* */
}

/* */

template <typename TRequest, typename TCallback>
void Lumen::Runtime::Internal::TBusRequestState<TRequest, void, TCallback>::InvokeCallback ( void *InErasedContext,
                                                                                             const FBusRequestContext &InContext,
                                                                                             const TRequest &InRequest ) noexcept
{
    TBusRequestState *Self = static_cast<TBusRequestState *>( InErasedContext );
    Self->Callback( InContext, InRequest );
}

/* */

template <typename TRequest, typename TCallback>
Lumen::FSubscription Lumen::Runtime::Internal::TBusRequestState<TRequest, void, TCallback>::MakeSubscription () noexcept
{
    return Subscribers.Subscribe( TDelegateCallback<const FBusRequestContext &, const TRequest &>{
        .Context  = this,
        .Function = &TBusRequestState::InvokeCallback,
    } );
}

/* */

template <typename TRequest, typename TCallback>
Lumen::Bool Lumen::Runtime::Internal::TBusRequestState<TRequest, void, TCallback>::Invoke (
    const void *InRequest, void *OutReply, const FBusRequestContext &InContext ) noexcept
{
    static_cast<void>( OutReply );
    ++DispatchDepth;
    Subscribers.Broadcast( InContext, *static_cast<const TRequest *>( InRequest ) );
    --DispatchDepth;
    return true;
}

/* */

template <typename TRequest, typename TCallback>
Lumen::Bool Lumen::Runtime::Internal::TBusRequestState<TRequest, void, TCallback>::HasResponder () const noexcept
{
    return Subscribers.Count() != 0ULL;
}

/**
 * FEngineBus
 */

template <typename TPayload>
void Lumen::Runtime::FEngineBus::Advertise ( const TBusEventTopic<TPayload> &InTopic, FStringView InOwner ) noexcept
{
    if ( Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic, InOwner ) ) [[likely]]
    {
        AddAdvertiser( *Topic, InOwner );
        Topic->ScriptCodec = Internal::EventScriptCodec<TPayload, FEngineBus>();
    }
}

/* */

template <typename TPayload>
void Lumen::Runtime::FEngineBus::Publish ( const TBusEventTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept
{
    DebugCheckAdvertised( InTopic.Name );
    Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic );

    if ( not Topic ) [[unlikely]]
    {
        return;
    }
    Topic->ScriptCodec = Internal::EventScriptCodec<TPayload, FEngineBus>();

    /**
     * INFO: Store the latest published value before notifying subscribers so new subscribers
     *       can receive it immediately.
     */

    if ( Topic->Retention == EBusTopicRetention::Latest )
    {
        Topic->Retained.Emplace( InValue );
    }

    /**
     * INFO: Broadcast the value to current subscribers.
     */

    Topic->Subscribers.Broadcast( InValue );
}

/* */

template <typename TPayload>
void Lumen::Runtime::FEngineBus::Withdraw ( const TBusEventTopic<TPayload> &InTopic, const FStringView InOwner ) noexcept
{
    if ( Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic ) )
    {
        Topic->Retained.Reset();
        RemoveAdvertiser( *Topic, InOwner );
    }
}

/* */

template <typename TPayload>
void Lumen::Runtime::FEngineBus::Advertise ( const TBusCommandTopic<TPayload> &InTopic, FStringView InOwner ) noexcept
{
    if ( Internal::TBusCommandTopicState<TPayload> *Topic = EnsureCommand( InTopic, InOwner ) ) [[likely]]
    {
        AddAdvertiser( *Topic, InOwner );
    }
}

/* */

template <typename TPayload>
Lumen::Bool Lumen::Runtime::FEngineBus::Send ( const TBusCommandTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept
{
    Internal::TBusCommandTopicState<TPayload> *Topic = EnsureCommand( InTopic );
    if ( not Topic ) [[unlikely]]
    {
        return false;
    }

    /**
     * INFO: A command with no subscriber is dropped, never queued and never retained: the loss is
     *       counted on the topic state and terminally logged once until a subscriber arrives.
     */
    if ( Topic->Subscribers.Count() == 0ULL ) [[unlikely]]
    {
        ++Topic->DroppedCommandCount;
        LogCommandDropOnce( *Topic, InTopic.Name );
        return false;
    }

    Topic->Subscribers.Broadcast( InValue );
    return true;
}

/* */

template <typename TPayload>
const TPayload *
Lumen::Runtime::FEngineBus::GetReplayValue ( const Internal::TBusTopicState<TPayload> *InTopicState ) const noexcept
{
    return ( InTopicState != nullptr and InTopicState->Retention == EBusTopicRetention::Latest and
             InTopicState->Retained.HasValue() )
               ? &*InTopicState->Retained
               : nullptr;
}

/* */

template <typename TState>
Lumen::FSubscription
Lumen::Runtime::FEngineBus::SubscribeToState ( TState *InTopicState,
                                               const TDelegateCallback<const typename TState::FPayload &> &InCallback,
                                               FStringView InOwner,
                                               const EBusTopicNeed InNeed,
                                               const typename TState::FPayload *InReplayValue ) noexcept
{
    if ( not InTopicState or InCallback.Function == nullptr ) [[unlikely]]
    {
        return {};
    }

    if ( InNeed == EBusTopicNeed::Required )
    {
        InTopicState->RequiredOwners.push_back( InOwner );
    }

    /**
     * INFO: A subscriber now exists: the next command-drop episode must be terminally logged again.
     */
    InTopicState->bNoSubscriberLogged = false;

    /**
     * INFO: Notify the subscriber immediately if a retained value is replayed (event topics only;
     *       command topics pass no replay value and therefore never replay).
     */
    if ( InReplayValue != nullptr )
    {
        InCallback.Function( InCallback.Context, *InReplayValue );
    }

    return InTopicState->Subscribers.Subscribe( InCallback );
}

/* */

template <typename TPayload>
Lumen::FSubscription Lumen::Runtime::FEngineBus::Subscribe ( const TBusEventTopic<TPayload> &InTopic,
                                                             const TDelegateCallback<const TPayload &> &InCallback,
                                                             FStringView InOwner,
                                                             const EBusTopicNeed InNeed ) noexcept
{
    Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic, InOwner );
    return SubscribeToState( Topic, InCallback, InOwner, InNeed, GetReplayValue( Topic ) );
}

/* */

template <auto InFunction, typename TPayload, typename TContext>
Lumen::FSubscription Lumen::Runtime::FEngineBus::Subscribe ( const TBusEventTopic<TPayload> &InTopic,
                                                             TContext *InContext,
                                                             FStringView InOwner,
                                                             const EBusTopicNeed InNeed ) noexcept
{
    Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic, InOwner );
    if ( InContext == nullptr ) [[unlikely]]
    {
        return {};
    }
    return SubscribeToState( Topic,
                             TDelegateCallback<const TPayload &>{
                                 .Context = InContext, .Function = &Internal::InvokeBusFunction<InFunction, TPayload, TContext> },
                             InOwner, InNeed, GetReplayValue( Topic ) );
}

/* */

template <typename TPayload>
Lumen::FSubscription Lumen::Runtime::FEngineBus::Subscribe ( const TBusCommandTopic<TPayload> &InTopic,
                                                             const TDelegateCallback<const TPayload &> &InCallback,
                                                             FStringView InOwner,
                                                             const EBusTopicNeed InNeed ) noexcept
{
    return SubscribeToState( EnsureCommand( InTopic, InOwner ), InCallback, InOwner, InNeed, nullptr );
}

/* */

template <auto InFunction, typename TPayload, typename TContext>
Lumen::FSubscription Lumen::Runtime::FEngineBus::Subscribe ( const TBusCommandTopic<TPayload> &InTopic,
                                                             TContext *InContext,
                                                             FStringView InOwner,
                                                             const EBusTopicNeed InNeed ) noexcept
{
    Internal::TBusCommandTopicState<TPayload> *Topic = EnsureCommand( InTopic, InOwner );
    if ( InContext == nullptr ) [[unlikely]]
    {
        return {};
    }
    return SubscribeToState( Topic,
                             TDelegateCallback<const TPayload &>{
                                 .Context = InContext, .Function = &Internal::InvokeBusFunction<InFunction, TPayload, TContext> },
                             InOwner, InNeed, nullptr );
}

/* */

template <typename TRequest, typename TReply, typename TCallback>
Lumen::FSubscription Lumen::Runtime::FEngineBus::Respond ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                                                           TCallback &&InHandler,
                                                           const FStringView InOwner ) noexcept
{
    const UInt64 RequestToken = Internal::GetBusTypeToken<TRequest>();
    const UInt64 ReplyToken   = Internal::GetBusTypeToken<TReply>();

    if ( Internal::FBusRequest *Existing = FindRequest( InTopic.Name ) )
    {
        if ( Existing->RequestToken != RequestToken or Existing->ReplyToken != ReplyToken )
        {
            Existing->bPayloadMismatch = true;
            Existing->MismatchOwner    = InOwner;
            return {};
        }

        /**
         * INFO: An entry left detached (module stop, rollback or live detach) is free for any
         *       owner, and an idle one (subscription released) for its own: the fresh
         *       registration below replaces it instead of leaving the topic unanswerable.
         */

        if ( Existing->DispatchDepth == 0U and
             ( Existing->bDetached or ( Existing->Owner == InOwner and not Existing->HasResponder() ) ) )
        {
            EraseRequest( Existing );
        }
        else
        {
            if ( not Existing->bDetached and Existing->HasResponder() )
            {
                Existing->ExtraResponders.push_back( InOwner );
            }
            return {};
        }
    }

    using FRequestState                  = Internal::TBusRequestState<TRequest, TReply, TCallback>;
    TUniquePtr<FRequestState> NewRequest = MakeUnique<FRequestState>( std::forward<TCallback>( InHandler ) );
    NewRequest->RequestToken             = RequestToken;
    NewRequest->ReplyToken               = ReplyToken;
    NewRequest->Owner                    = InOwner;
    NewRequest->ScriptCodec              = Internal::RequestScriptCodec<TRequest, TReply, FEngineBus>();

    FSubscription Subscription = NewRequest->MakeSubscription();
    InsertRequest( InTopic.Name, std::move( NewRequest ) );

    return Subscription;
}

/* */

template <typename TRequest, typename TReply>
Lumen::TExpected<TReply, Lumen::Runtime::EBusError> Lumen::Runtime::FEngineBus::Request (
    const TBusRequestTopic<TRequest, TReply> &InTopic, const TRequest &InRequest, const FBusRequestContext &InContext ) noexcept
{
    Internal::FBusRequest *Entry = FindRequest( InTopic.Name );
    if ( Entry == nullptr or Entry->bDetached or not Entry->HasResponder() ) [[unlikely]]
    {
        return MakeUnexpected( EBusError::NoResponder );
    }

    if ( Entry->bPayloadMismatch or Entry->RequestToken != Internal::GetBusTypeToken<TRequest>() or
         Entry->ReplyToken != Internal::GetBusTypeToken<TReply>() ) [[unlikely]]
    {
        return MakeUnexpected( EBusError::PayloadMismatch );
    }

    if constexpr ( Concepts::CIsVoid<TReply> )
    {
        const Bool bInvoked = Entry->Invoke( &InRequest, nullptr, InContext );
        if ( not bInvoked ) [[unlikely]]
        {
            return MakeUnexpected( EBusError::NoResponder );
        }
        return {};
    }
    else
    {
        /**
         * INFO: Allocate storage for the reply and invoke the request.
         */

        alignas( TReply ) UInt8 Storage[sizeof( TReply )];
        const Bool bInvoked = Entry->Invoke( &InRequest, Storage, InContext );
        if ( not bInvoked ) [[unlikely]]
        {
            return MakeUnexpected( EBusError::NoResponder );
        }

        /**
         * INFO: Then store the reply value in the result. (and dtor the storage)
         */

        TReply *Value = reinterpret_cast<TReply *>( Storage );
        TExpected<TReply, EBusError> Result( std::move( *Value ) );

        Value->~TReply();
        return Result;
    }
}

/* */

template <typename TState, typename TFind, typename TInsert>
TState *Lumen::Runtime::FEngineBus::EnsureChannel ( FStringView InName,
                                                    const EBusTopicRetention InRetention,
                                                    const FStringView InOwner,
                                                    TFind &&InFind,
                                                    TInsert &&InInsert ) noexcept
{
    const UInt64 Token = Internal::GetBusTypeToken<typename TState::FPayload>();

    if ( Internal::FBusTopic *Existing = InFind( InName ) )
    {
        /**
         * INFO: If the channel already exists, check if the payload type matches.
         */
        if ( Existing->TypeToken != Token )
        {
            Existing->bPayloadMismatch = true;
            if ( not InOwner.empty() )
            {
                Existing->MismatchOwner = InOwner;
            }
            return nullptr;
        }
        return static_cast<TState *>( Existing );
    }

    /**
     * INFO: Otherwise, create the channel state and insert it into its registry.
     */
    auto NewState       = MakeUnique<TState>();
    NewState->TypeToken = Token;
    NewState->Retention = InRetention;

    TState *Result = NewState.Get();
    InInsert( InName, std::move( NewState ) );
    return Result;
}

/* */

template <typename TPayload>
Lumen::Runtime::Internal::TBusTopicState<TPayload> *
Lumen::Runtime::FEngineBus::EnsureTopic ( const TBusEventTopic<TPayload> &InTopic, const FStringView InOwner ) noexcept
{
    return EnsureChannel<Internal::TBusTopicState<TPayload>>(
        InTopic.Name, InTopic.Retention, InOwner,
        [this] ( const FStringView InName ) noexcept -> Internal::FBusTopic *
    {
        return FindTopic( InName );
    }, [this] ( const FStringView InName, TUniquePtr<Internal::TBusTopicState<TPayload>> InState ) noexcept
    {
        InsertTopic( InName, std::move( InState ) );
    } );
}

/* */

template <typename TPayload>
Lumen::Runtime::Internal::TBusCommandTopicState<TPayload> *
Lumen::Runtime::FEngineBus::EnsureCommand ( const TBusCommandTopic<TPayload> &InTopic, const FStringView InOwner ) noexcept
{
    Internal::TBusCommandTopicState<TPayload> *const Command = EnsureChannel<Internal::TBusCommandTopicState<TPayload>>(
        InTopic.Name, EBusTopicRetention::None, InOwner,
        [this] ( const FStringView InName ) noexcept -> Internal::FBusTopic *
    {
        return FindCommand( InName );
    }, [this] ( const FStringView InName, TUniquePtr<Internal::TBusCommandTopicState<TPayload>> InState ) noexcept
    {
        InsertCommand( InName, std::move( InState ) );
    } );

    /**
     * INFO: Every side of a command names the same payload, so whoever reaches it installs the codec.
     */
    if ( Command != nullptr )
    {
        Command->ScriptCodec = Internal::CommandScriptCodec<TPayload, FEngineBus>();
    }
    return Command;
}

/* */

template <typename TActorType, typename TEvent>
void Lumen::Runtime::FEngineBus::Relay ( const TActorRef<TActorType> &InActor,
                                         const TBusEventTopic<TEvent> &InTopic,
                                         FStringView InOwner ) noexcept
{
    static_assert( Concepts::CActorEvent<TEvent>, "FEngineBus::Relay: TEvent must carry an EventName schema (CActorEvent)." );
    static_assert( Concepts::CEventListed<TActorType, TEvent>,
                   "FEngineBus::Relay: TActorType does not list TEvent in its Events." );

    const UInt64 WorldId = InActor.GetWorldId();
    const UInt64 ActorId = static_cast<UInt64>( InActor.GetId() );
    const UInt64 EventId = static_cast<UInt64>( TEvent::EventName.Id );
    if ( WorldId == 0ULL or ActorId == 0ULL ) [[unlikely]]
    {
        LogInvalidRelay( InOwner );
        return;
    }

    if ( HasRelay( WorldId, ActorId, EventId, InTopic.Name ) ) [[unlikely]]
    {
        LogDuplicateRelay( InOwner, InTopic.Name );
        return;
    }

    /**
     * INFO: Relay implies advertising the event topic, like Publish does at module level:
     *       the relay is the publisher of this channel.
     */
    Advertise( InTopic, InOwner );

    using FBinding = Internal::TRelayBinding<TEvent>;
    auto Binding   = MakeUnique<FBinding>( this, InTopic );

    Internal::FRelayEntry Entry;
    Entry.Owner     = FString( InOwner );
    Entry.TopicName = FString( InTopic.Name );
    Entry.WorldId   = WorldId;
    Entry.ActorId   = ActorId;
    Entry.EventId   = EventId;
    Entry.Retention = InTopic.Retention;
    Entry.Binding   = std::move( Binding );

    /**
     * INFO: The entry is inserted BEFORE the Latest replay, and the replay runs under the
     *       publication guard: a subscriber detaching its owner during the replay tombstones
     *       the entry instead of leaving a zombie relay behind (EndRelayPublication then
     *       compacts it), and a recursive re-registration of the same relay sees the pending
     *       entry and is rejected as a duplicate instead of recursing unboundedly.
     */
    Internal::FRelayBinding *const BindingPtr = Entry.Binding.Get();
    if ( not InsertRelay( std::move( Entry ) ) ) [[unlikely]]
    {
        return;
    }

    if ( InTopic.Retention == EBusTopicRetention::Latest )
    {
        if ( const TOptional<FMessage> Cached = FindCachedEvent( WorldId, ActorId, EventId ) )
        {
            BeginRelayPublication();
            BindingPtr->PublishEvent( *Cached );
            EndRelayPublication();
        }
    }
}
