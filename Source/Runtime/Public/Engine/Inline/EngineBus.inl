/**G
 * @file EngineBus.inl
 * @brief Inline implementation of the typed Runtime bus.
 */

#pragma once

#include <Concepts/IsVoid.hpp>
#include <Engine/EngineBus.hpp>
#include <Templates/Hash.hpp>
#include <Templates/Invoke.hpp>

/**
 * Internal
 */

template <typename TPayload> Lumen::UInt64 Lumen::Runtime::Internal::GetBusTypeToken () noexcept
{
    return FHash::TypeHash<TPayload>();
}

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
    void *InErasedContext, const TRequest &InRequest, TOptional<TReply> &OutReply ) noexcept
{
    TBusRequestState *Self = static_cast<TBusRequestState *>( InErasedContext );
    OutReply.Emplace( Self->Callback( InRequest ) );
}

/* */

template <typename TRequest, typename TReply, typename TCallback>
Lumen::FSubscription Lumen::Runtime::Internal::TBusRequestState<TRequest, TReply, TCallback>::MakeSubscription () noexcept
{
    return Subscribers.Subscribe( TDelegateCallback<const TRequest &, TOptional<TReply> &>{
        .Context  = this,
        .Function = &TBusRequestState::InvokeCallback,
    } );
}

/* */

template <typename TRequest, typename TReply, typename TCallback>
Lumen::Bool Lumen::Runtime::Internal::TBusRequestState<TRequest, TReply, TCallback>::Invoke ( const void *InRequest,
                                                                                              void *OutReply ) noexcept
{
    TOptional<TReply> Reply;
    Subscribers.Broadcast( *static_cast<const TRequest *>( InRequest ), Reply );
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
                                                                                             const TRequest &InRequest ) noexcept
{
    TBusRequestState *Self = static_cast<TBusRequestState *>( InErasedContext );
    Self->Callback( InRequest );
}

/* */

template <typename TRequest, typename TCallback>
Lumen::FSubscription Lumen::Runtime::Internal::TBusRequestState<TRequest, void, TCallback>::MakeSubscription () noexcept
{
    return Subscribers.Subscribe( TDelegateCallback<const TRequest &>{
        .Context  = this,
        .Function = &TBusRequestState::InvokeCallback,
    } );
}

/* */

template <typename TRequest, typename TCallback>
Lumen::Bool Lumen::Runtime::Internal::TBusRequestState<TRequest, void, TCallback>::Invoke ( const void *InRequest,
                                                                                            void *OutReply ) noexcept
{
    static_cast<void>( OutReply );
    Subscribers.Broadcast( *static_cast<const TRequest *>( InRequest ) );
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
    if ( Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic ) ) [[likely]]
    {
        Topic->Advertisers.push_back( InOwner );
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

template <typename TPayload> void Lumen::Runtime::FEngineBus::Withdraw ( const TBusEventTopic<TPayload> &InTopic ) noexcept
{
    if ( Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic ) )
    {
        Topic->Retained.Reset();
    }
}

/* */

template <typename TPayload>
Lumen::FSubscription Lumen::Runtime::FEngineBus::Subscribe ( const TBusEventTopic<TPayload> &InTopic,
                                                             const TDelegateCallback<const TPayload &> &InCallback,
                                                             FStringView InOwner,
                                                             const EBusTopicNeed InNeed ) noexcept
{
    Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic );
    if ( not Topic or InCallback.Function == nullptr ) [[unlikely]]
    {
        return {};
    }

    /**
     * INFO: Store the required owner if the topic needs it.
     */

    if ( InNeed == EBusTopicNeed::Required )
    {
        Topic->RequiredOwners.push_back( InOwner );
    }

    /**
     * INFO: Notify the subscriber immediately if the topic has a retained value.
     */

    if ( Topic->Retention == EBusTopicRetention::Latest and Topic->Retained.HasValue() )
    {
        InCallback.Function( InCallback.Context, *Topic->Retained );
    }

    return Topic->Subscribers.Subscribe( InCallback );
}

/* */

template <auto InFunction, typename TPayload, typename TContext>
Lumen::FSubscription Lumen::Runtime::FEngineBus::Subscribe ( const TBusEventTopic<TPayload> &InTopic,
                                                             TContext *InContext,
                                                             FStringView InOwner,
                                                             const EBusTopicNeed InNeed ) noexcept
{
    Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic );
    if ( not Topic or InContext == nullptr ) [[unlikely]]
    {
        return {};
    }

    /**
     * INFO: Store the required owner if the topic needs it.
     */

    if ( InNeed == EBusTopicNeed::Required )
    {
        Topic->RequiredOwners.push_back( InOwner );
    }

    /**
     * INFO: Notify the subscriber immediately if the topic has a retained value.
     */

    if ( Topic->Retention == EBusTopicRetention::Latest and Topic->Retained.HasValue() )
    {
        Invoke( InFunction, InContext, *Topic->Retained );
    }
    return Topic->Subscribers.template Subscribe<InFunction>( InContext );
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
        }
        else if ( not Existing->bDetached and Existing->HasResponder() )
        {
            Existing->ExtraResponders.push_back( InOwner );
        }
        return {};
    }

    using FRequestState                  = Internal::TBusRequestState<TRequest, TReply, TCallback>;
    TUniquePtr<FRequestState> NewRequest = MakeUnique<FRequestState>( std::forward<TCallback>( InHandler ) );
    NewRequest->RequestToken             = RequestToken;
    NewRequest->ReplyToken               = ReplyToken;
    NewRequest->Owner                    = InOwner;

    FSubscription Subscription = NewRequest->MakeSubscription();
    InsertRequest( InTopic.Name, std::move( NewRequest ) );

    return Subscription;
}

/* */

template <typename TRequest, typename TReply>
Lumen::TExpected<TReply, Lumen::Runtime::EBusError>
Lumen::Runtime::FEngineBus::Request ( const TBusRequestTopic<TRequest, TReply> &InTopic, const TRequest &InRequest ) noexcept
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
        const Bool bInvoked = Entry->Invoke( &InRequest, nullptr );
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
        const Bool bInvoked = Entry->Invoke( &InRequest, Storage );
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

template <typename TPayload>
Lumen::Runtime::Internal::TBusTopicState<TPayload> *
Lumen::Runtime::FEngineBus::EnsureTopic ( const TBusEventTopic<TPayload> &InTopic ) noexcept
{
    const UInt64 Token = Internal::GetBusTypeToken<TPayload>();

    if ( Internal::FBusTopic *Existing = FindTopic( InTopic.Name ) )
    {
        /**
         * INFO: If the topic already exists, check if the payload type matches.
         */

        if ( Existing->TypeToken != Token )
        {
            Existing->bPayloadMismatch = true;
            return nullptr;
        }
        return static_cast<Internal::TBusTopicState<TPayload> *>( Existing );
    }

    /**
     * INFO: Otherwise, create a new topic
     */

    auto NewTopic       = MakeUnique<Internal::TBusTopicState<TPayload>>();
    NewTopic->TypeToken = Token;
    NewTopic->Retention = InTopic.Retention;

    /**
     * INFO: And insert it into the bus.
     */

    Internal::TBusTopicState<TPayload> *Result = NewTopic.Get();
    InsertTopic( InTopic.Name, std::move( NewTopic ) );

    return Result;
}
