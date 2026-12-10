/**
 * @file ActorMessage.cpp
 * @brief FMessage implementation for Lumen.
 */

#include <Actor/ActorMessage.hpp>

/**
 * Public
 */

Lumen::FMessage Lumen::FMessage::Make ( const FMessageId InType, const FActorId InSender ) noexcept
{
    FMessage Msg;
    Msg.Type   = InType;
    Msg.Sender = InSender;
    return Msg;
}
