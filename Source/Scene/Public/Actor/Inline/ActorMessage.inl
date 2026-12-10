/**
 * @file ActorMessage.inl
 * @brief Actor message inline implementation
 */

#pragma once

#include <Actor/ActorMessage.hpp>

#include <cstring>
#include <memory>

/**
 * FMessage
 */

template <Lumen::Concepts::CActorMessage TPayloadType>
    requires( Lumen::Concepts::CTriviallyCopyablePayload<TPayloadType> and
              sizeof( TPayloadType ) <= Lumen::FMessageMaxPayloadSize and
              alignof( TPayloadType ) <= Lumen::FMessagePayloadAlignment )
Lumen::FMessage Lumen::FMessage::Make ( const FActorId InSender, const TPayloadType &InPayload ) noexcept
{
    FMessage Msg;
    Msg.Type        = TPayloadType::MessageSchema.Id;
    Msg.Sender      = InSender;
    Msg.PayloadSize = static_cast<UInt16>( sizeof( TPayloadType ) );
    std::memcpy( Msg.PayloadData, &InPayload, sizeof( TPayloadType ) );
    return Msg;
}

/* */

template <Lumen::Concepts::CActorEvent TPayloadType>
    requires( Lumen::Concepts::CTriviallyCopyablePayload<TPayloadType> and
              sizeof( TPayloadType ) <= Lumen::FMessageMaxPayloadSize and
              alignof( TPayloadType ) <= Lumen::FMessagePayloadAlignment )
Lumen::FMessage Lumen::FMessage::MakeEvent ( const FActorId InSender, const TPayloadType &InPayload ) noexcept
{
    FMessage Msg;
    Msg.Type        = TPayloadType::EventName.Id;
    Msg.Sender      = InSender;
    Msg.PayloadSize = static_cast<UInt16>( sizeof( TPayloadType ) );
    std::memcpy( Msg.PayloadData, &InPayload, sizeof( TPayloadType ) );
    return Msg;
}

/* */

template <Lumen::Concepts::CTriviallyCopyablePayload TPayloadType>
    requires( sizeof( TPayloadType ) <= Lumen::FMessageMaxPayloadSize and
              alignof( TPayloadType ) <= Lumen::FMessagePayloadAlignment )
Lumen::FMessage Lumen::FMessage::Make ( const FMessageId InType, const FActorId InSender, const TPayloadType &InPayload ) noexcept
{
    FMessage Msg;
    Msg.Type        = InType;
    Msg.Sender      = InSender;
    Msg.PayloadSize = static_cast<UInt16>( sizeof( TPayloadType ) );
    std::memcpy( Msg.PayloadData, &InPayload, sizeof( TPayloadType ) );
    return Msg;
}

/* */

template <Lumen::Concepts::CTriviallyCopyablePayload TPayloadType>
    requires( sizeof( TPayloadType ) <= Lumen::FMessageMaxPayloadSize and
              alignof( TPayloadType ) <= Lumen::FMessagePayloadAlignment )
TPayloadType Lumen::FMessage::GetPayloadUnchecked () const noexcept
{
#if defined( __cpp_lib_start_lifetime_as ) && __cpp_lib_start_lifetime_as >= 202207L
    return *std::start_lifetime_as<TPayloadType>( PayloadData );
#else
    TPayloadType Storage;
    std::memcpy( &Storage, PayloadData, sizeof( TPayloadType ) );
    return Storage;
#endif
}

/* */

template <Lumen::Concepts::CActorMessage TPayloadType>
    requires( Lumen::Concepts::CTriviallyCopyablePayload<TPayloadType> and
              sizeof( TPayloadType ) <= Lumen::FMessageMaxPayloadSize and
              alignof( TPayloadType ) <= Lumen::FMessagePayloadAlignment )
Lumen::TOptional<TPayloadType> Lumen::FMessage::GetPayload () const noexcept
{
    if ( Type != TPayloadType::MessageSchema.Id or PayloadSize != sizeof( TPayloadType ) )
    {
        return {};
    }
    return TOptional<TPayloadType>( GetPayloadUnchecked<TPayloadType>() );
}

/* */

template <Lumen::Concepts::CActorEvent TPayloadType>
    requires( Lumen::Concepts::CTriviallyCopyablePayload<TPayloadType> and
              sizeof( TPayloadType ) <= Lumen::FMessageMaxPayloadSize and
              alignof( TPayloadType ) <= Lumen::FMessagePayloadAlignment )
Lumen::TOptional<TPayloadType> Lumen::FMessage::GetEvent () const noexcept
{
    if ( Type != TPayloadType::EventName.Id or PayloadSize != sizeof( TPayloadType ) )
    {
        return {};
    }
    return TOptional<TPayloadType>( GetPayloadUnchecked<TPayloadType>() );
}
