/**
 * @file TypedActor.inl
 * @brief Typed actor inline implementation.
 */

#pragma once

#include <Actor/TypedActor.hpp>

#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>

/**
 * Public
 */

template <typename TDerived> Lumen::TActor<TDerived>::TActor ( const ActorID InId ) noexcept : AActor( InId )
{
    /* */
}

/* */

template <typename TDerived> void Lumen::TActor<TDerived>::Receive ( const FMessage &InMessage ) noexcept
{
    /**
     * INFO: The Messages requirement and the dispatch alias live here, not at class scope: TActor is
     *       instantiated as the base of a still-incomplete TDerived, and only member-function bodies are
     *       instantiated once the derived type is complete.
     */
    static_assert( requires { typename TDerived::Messages; },
                   "TActor<TDerived>: TDerived must declare using Messages = TMessageList<...>." );

    using Dispatch = Internal::TTypedActorDispatch<TDerived, typename TDerived::Messages>;

    for ( USize Index = 0ULL; Index < Dispatch::Count; ++Index )
    {
        const Internal::FActorDispatchEntry &Entry = Dispatch::Entries[Index];
        if ( Entry.Id == InMessage.Type )
        {
            Entry.Handler( this, InMessage );
            return;
        }
    }

    Internal::LogUnknownMessageOnce( GetTypeID(), InMessage.Type );
}

/* */

template <typename TDerived> Lumen::USize Lumen::TActor<TDerived>::GetTypeID () const noexcept
{
    return Internal::TActorTypeRegistry<TDerived>::ID;
}

/* */

template <typename TDerived> void Lumen::TActor<TDerived>::OnBeginPlay () noexcept
{
    if constexpr ( requires( TDerived &InDerived ) { InDerived.OnSpawn(); } )
    {
        static_cast<TDerived *>( this )->OnSpawn();
    }
}

/* */

template <typename TDerived> void Lumen::TActor<TDerived>::OnTick ( Float64 InDeltaTime ) noexcept
{
    static_assert( not Internal::CHasFloat32OnTickOtherForm<TDerived>,
                   "TActor<TDerived>: the OnTick(Float32) hook must be public void(Float32) noexcept." );

    if constexpr ( Internal::CHasFloat32OnTick<TDerived> )
    {
        static_cast<TDerived *>( this )->OnTick( static_cast<Float32>( InDeltaTime ) );
    }
}

/* */

template <typename TDerived> void Lumen::TActor<TDerived>::OnFixedTick ( Float64 InDeltaTime ) noexcept
{
    static_assert( not Internal::CHasFloat32OnFixedTickOtherForm<TDerived>,
                   "TActor<TDerived>: the OnFixedTick(Float32) hook must be public void(Float32) noexcept." );

    if constexpr ( Internal::CHasFloat32OnFixedTick<TDerived> )
    {
        static_cast<TDerived *>( this )->OnFixedTick( static_cast<Float32>( InDeltaTime ) );
    }
}

/* */

template <typename TDerived, Lumen::Concepts::CActorMessage... TMessages>
template <typename TMessage>
void Lumen::Internal::TTypedActorDispatch<TDerived, Lumen::TMessageList<TMessages...>>::DispatchOne (
    AActor *InSelf, const FMessage &InMessage ) noexcept
{
    static_assert( requires( TDerived &InDerived, const TMessage &InPayload ) { InDerived.Handle( InPayload ); },
                   "TActor: the derived type lists a message in Messages without a matching "
                   "Handle(const TMessage&) overload." );

    const TOptional<TMessage> Payload = InMessage.TryGetPayload<TMessage>();
    if ( not Payload ) [[unlikely]]
    {
        LogInvalidMessageOnce( InSelf->GetTypeID(), InMessage.Type );
        return;
    }
    if constexpr ( requires { Payload->IsValid(); } )
    {
        if ( not Payload->IsValid() ) [[unlikely]]
        {
            LogInvalidMessageOnce( InSelf->GetTypeID(), InMessage.Type );
            return;
        }
    }

    static_cast<TDerived *>( InSelf )->Handle( *Payload );
}

/* */

template <typename TDerived>
template <Lumen::Concepts::CActorEvent TEvent>
void Lumen::TActor<TDerived>::Emit ( const TEvent &InEvent ) noexcept
{
    static_assert( Lumen::Concepts::CEventListed<TDerived, TEvent>,
                   "TActor::Emit: the event type is not listed in TDerived::Events." );
    static_assert( Lumen::Concepts::CTriviallyCopyable<TEvent> and sizeof( TEvent ) <= Lumen::MaxActorMessagePayloadSize and
                       alignof( TEvent ) <= 16ULL,
                   "TActor::Emit: events must be trivially copyable and fit the protocol payload bound." );

    const FMessage Message = FMessage::MakeEvent<TEvent>( GetId(), InEvent );

    if ( const TExpected<void, EActorSendError> Result = GetEmitContext().EmitEvent( Message ); not Result ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogActor, "TActor: event emission rejected (error {}).", Lumen::Meta::EnumName( Result.Error() ) );
    }
}
