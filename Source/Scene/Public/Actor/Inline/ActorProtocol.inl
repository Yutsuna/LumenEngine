/**
 * @file ActorProtocol.inl
 * @brief Actor protocol inline implementation.
 */

#pragma once

#include <Actor/ActorProtocol.hpp>

/**
 * Public
 */

constexpr Lumen::FMessageSchema::FMessageSchema ( Lumen::FStringView InName, const Lumen::UInt64 InVersion ) noexcept
    : Name( InName ), Version( InVersion ), Id( Lumen::FHash::StringHash( InName ) )
{
    /* */
}

/**
 *
 */

constexpr Lumen::FEventSchema::FEventSchema ( Lumen::FStringView InName ) noexcept
    : Name( InName ), Id( Lumen::FHash::StringHash( InName ) )
{
    /* */
}

/**
 *
 */

template <Lumen::Concepts::CActorMessage... TMessages>
consteval Lumen::Bool Lumen::TMessageList<TMessages...>::EntriesAreValid () noexcept
{
    return ( ( Lumen::Concepts::CTriviallyCopyable<TMessages> and sizeof( TMessages ) <= Lumen::MaxActorMessagePayloadSize and
               alignof( TMessages ) <= 16ULL and TMessages::MessageSchema.Id != Lumen::InvalidMessageId ) and
             ... and true );
}

/**
 *
 */

template <Lumen::Concepts::CActorMessage... TMessages>
consteval Lumen::Bool Lumen::TMessageList<TMessages...>::IdentitiesAreUnique () noexcept
{
    constexpr Lumen::FMessageId Identities[Count != 0ULL ? Count : 1ULL] = { TMessages::MessageSchema.Id... };

    for ( Lumen::USize OuterIndex = 0ULL; OuterIndex < Count; ++OuterIndex )
    {
        for ( Lumen::USize InnerIndex = OuterIndex + 1ULL; InnerIndex < Count; ++InnerIndex )
        {
            if ( Identities[OuterIndex] == Identities[InnerIndex] )
            {
                return false;
            }
        }
    }
    return true;
}

/**
 *
 */

template <Lumen::Concepts::CActorEvent... TEvents>
consteval Lumen::Bool Lumen::TEventList<TEvents...>::EntriesAreValid () noexcept
{
    return ( ( Lumen::Concepts::CTriviallyCopyable<TEvents> and sizeof( TEvents ) <= Lumen::MaxActorMessagePayloadSize and
               alignof( TEvents ) <= 16ULL and TEvents::EventName.Id != Lumen::InvalidMessageId ) and
             ... and true );
}

/**
 *
 */

template <Lumen::Concepts::CActorEvent... TEvents>
consteval Lumen::Bool Lumen::TEventList<TEvents...>::IdentitiesAreUnique () noexcept
{
    constexpr Lumen::FMessageId Identities[Count != 0ULL ? Count : 1ULL] = { TEvents::EventName.Id... };

    for ( Lumen::USize OuterIndex = 0ULL; OuterIndex < Count; ++OuterIndex )
    {
        for ( Lumen::USize InnerIndex = OuterIndex + 1ULL; InnerIndex < Count; ++InnerIndex )
        {
            if ( Identities[OuterIndex] == Identities[InnerIndex] )
            {
                return false;
            }
        }
    }
    return true;
}

/**
 *
 */

template <Lumen::Concepts::CActorMessage TMessage> Lumen::FMessageSchemaRecord Lumen::FMessageSchemaRecord::Of ()
{
    return FMessageSchemaRecord{ .Name        = Lumen::FString{ TMessage::MessageSchema.Name },
                                 .Id          = TMessage::MessageSchema.Id,
                                 .Version     = TMessage::MessageSchema.Version,
                                 .PayloadSize = sizeof( TMessage ) };
}
